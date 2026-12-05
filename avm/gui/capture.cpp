#include "capture.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <memory>
#include <map>
#include <regex>
#include <chrono>
#include <cmath>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavdevice/avdevice.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavformat/avformat.h>
#include <libavutil/pixdesc.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libavutil/time.h>
}

// FFmpeg 4.x (Ubuntu 20.04, DragonOS FocalX) as well as 5.x+: the channel layout
// API came in 5.1 (libavutil 57.24), devices' media types in 5.0 (libavdevice 59)
#define AVM_FF_CH_LAYOUT (LIBAVUTIL_VERSION_INT >= AV_VERSION_INT(57, 24, 100))
#define AVM_FF_MEDIA_TYPES (LIBAVDEVICE_VERSION_MAJOR >= 59)

namespace avm {

static std::string av_err(int e) {
    char b[AV_ERROR_MAX_STRING_SIZE] = {0};
    av_strerror(e, b, sizeof b);
    return b;
}

// FFmpeg's own messages while an input opens, on this thread: why a camera
// couldn't be opened (dshow's "Could not run graph", "Could not find video
// device", ...), for the error line -- FFmpeg's error code alone says little
static thread_local std::vector<std::string>* t_ffmsgs = nullptr;
static thread_local int t_fflevel = AV_LOG_WARNING;     // (a camera's modes listed: AV_LOG_INFO)
static void ff_log(void* avcl, int level, const char* fmt, va_list vl) {
    if (t_ffmsgs && level <= t_fflevel && t_ffmsgs->size() < (t_fflevel > AV_LOG_WARNING ? 400u : 12u)) {
        char b[512];
        va_list c;
        va_copy(c, vl);
        vsnprintf(b, sizeof b, fmt, c);
        va_end(c);
        std::string s(b);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
        if (!s.empty() && (t_ffmsgs->empty() || t_ffmsgs->back() != s)) t_ffmsgs->push_back(s);
    }
    if (level <= AV_LOG_ERROR) av_log_default_callback(avcl, level, fmt, vl);   // (stderr: errors only, as before)
}
struct FfMessages {     // collects them for its lifetime
    std::vector<std::string> m;
    FfMessages() { t_ffmsgs = &m; }
    ~FfMessages() { t_ffmsgs = nullptr; }
    std::string text() const {
        std::string s;
        for (const auto& l : m) {
            if (s.size() + l.size() > 320) break;
            s += (s.empty() ? "" : "; ") + l;
        }
        return s;
    }
    bool has(const char* t) const {
        for (const auto& l : m) if (l.find(t) != std::string::npos) return true;
        return false;
    }
};

static void register_devices() {
    static bool done = false;
    if (!done) {
        avdevice_register_all();
        av_log_set_level(AV_LOG_INFO);   // (ff_log: only errors reach stderr; the rest collected while opening)
        av_log_set_callback(ff_log);
        done = true;
    }
}

// a Windows camera's modes (FFmpeg's dshow list_options): its sizes, frame rates
// and formats -- the one closest to w x h (the smallest at least that big, else
// the biggest), as dshow options; note: what was picked, and a warning if it's far bigger
struct CamMode { std::string key, val; int w, h; double fps; std::string fps_s; };
// FFmpeg's list: "pixel_format=nv12" / "vcodec=mjpeg", then its "min s=WxH fps=F max s=WxH
// fps=F" -- on the same line or the next, as FFmpeg's versions print it
static std::vector<CamMode> dshow_parse(const std::vector<std::string>& lines) {
    static const std::regex fmtRe(R"((vcodec|pixel_format)=(\S+))");
    static const std::regex sizeRe(R"(min s=(\d+)x(\d+) fps=([\d.]+) max s=(\d+)x(\d+) fps=([\d.]+))");
    std::vector<CamMode> modes;
    std::string key, val;
    for (const auto& l : lines) {
        std::smatch m;
        if (std::regex_search(l, m, fmtRe)) { key = m[1].str(); val = m[2].str(); }
        if (key.empty() || !std::regex_search(l, m, sizeRe)) continue;
        // (min and max the same size, as cameras list them: one mode per line; else its max)
        modes.push_back({key, val, std::stoi(m[4].str()), std::stoi(m[5].str()), std::stod(m[6].str()), m[6].str()});
    }
    return modes;
}
static std::map<std::string, std::string> dshow_choose(const std::vector<CamMode>& modes, int w, int h, double fps,
                                                       std::string& note, bool& tooBig);
static std::map<std::string, std::string> dshow_pick(const std::string& url, int w, int h, double fps, std::string& note,
                                                     bool& tooBig) {
    std::vector<CamMode> modes;
    {
        FfMessages ff;
        t_fflevel = AV_LOG_INFO;
        const AVInputFormat* ifmt = av_find_input_format("dshow");
        AVDictionary* o = nullptr;
        av_dict_set(&o, "list_options", "true", 0);
        AVFormatContext* fc = nullptr;
        if (ifmt && avformat_open_input(&fc, url.c_str(), const_cast<AVInputFormat*>(ifmt), &o) >= 0) avformat_close_input(&fc);
        av_dict_free(&o);
        t_fflevel = AV_LOG_WARNING;
        modes = dshow_parse(ff.m);
    }
    return dshow_choose(modes, w, h, fps, note, tooBig);
}
static std::map<std::string, std::string> dshow_choose(const std::vector<CamMode>& modes, int w, int h, double fps,
                                                       std::string& note, bool& tooBig) {
    if (modes.empty()) { note = "its modes couldn't be listed: its default used"; return {}; }
    const CamMode* best = nullptr;
    auto better = [&](const CamMode& a, const CamMode& b) {     // a over b
        const bool ab = a.w >= w && a.h >= h, bb = b.w >= w && b.h >= h;
        if (ab != bb) return ab;                                  // big enough first
        const long long aa = (long long)a.w * a.h, ba = (long long)b.w * b.h;
        if (aa != ba) return ab ? aa < ba : aa > ba;              // then the smallest such (else the biggest)
        const bool af = a.fps >= fps, bf = b.fps >= fps;
        if (af != bf) return af;                                  // fast enough
        if ((a.key == "pixel_format") != (b.key == "pixel_format")) return a.key == "pixel_format";   // raw: no decoding
        return a.fps < b.fps;
    };
    for (const auto& m : modes) if (!best || better(m, *best)) best = &m;
    char b[200];
    snprintf(b, sizeof b, "%dx%d %s %g fps (of %d modes; AVM needs %dx%d)", best->w, best->h, best->val.c_str(), best->fps,
             (int)modes.size(), w, h);
    note = b;
    tooBig = (long long)best->w * best->h > 4LL * w * h && best->w * best->h > 1280 * 720;
    if (best->w < w || best->h < h) note += ", smaller than needed: scaled up";
    return {{best->key, best->val}, {"video_size", std::to_string(best->w) + "x" + std::to_string(best->h)}, {"framerate", best->fps_s}};
}

// a camera that wouldn't open: what FFmpeg said, the cameras there are, and the usual causes
static std::string camera_help(const CaptureInput& in, const FfMessages& ff) {
    std::string s;
    if (!ff.m.empty()) s += " -- FFmpeg: " + ff.text();
    if (in.format == "dshow") {
        std::vector<std::string> cams = Capture::devices("dshow", true);
        std::string list;
        for (const auto& c : cams) list += (list.empty() ? "" : ", ") + c;
        s += " -- Windows' cameras: " + (list.empty() ? std::string("none found") : list);
        if (ff.has("Could not find video device") || ff.has("Could not enumerate"))
            s += ". Pick the camera again in Config, TX media (its name may have changed)";
        else if (ff.has("Could not set video options") || ff.has("video_size"))
            s += ". The camera doesn't offer the picture size or frame rate asked for";
        else
            s += ". Close any other program using the camera (Teams, Zoom, a browser, the Camera app), and check "
                 "Windows Settings, Privacy & security, Camera: \"Let desktop apps access your camera\" must be On";
    } else if (in.format == "v4l2") {
        s += ". Check the camera is plugged in and not in use by another program";
    }
    return s;
}

void Capture::start(const CaptureInput& in, FrameFn frame, LogFn log, FrameFn audio) {
    stop();
    stop_ = false;
    running_ = true;
    th_ = std::thread([this, in, frame, log, audio] {
        run(in, frame, log, audio);
        running_ = false;
    });
}

void Capture::stop() {
    stop_ = true;
    if (th_.joinable()) th_.join();
}

namespace {
// one stream taken from the input: its decoder and filter chain
struct Decode {
    int si = -1;
    AVStream* st = nullptr;
    bool video = true, keyed = false;
    std::string chain;
    AVCodecContext* dec = nullptr;
    AVFilterGraph* graph = nullptr;
    AVFilterContext *src = nullptr, *sink = nullptr;
    AVFrame* raw = av_frame_alloc();
    AVFrame* out = av_frame_alloc();
    ~Decode() {
        avfilter_graph_free(&graph);
        avcodec_free_context(&dec);
        av_frame_free(&raw);
        av_frame_free(&out);
    }
};
// what the capture thread owns, freed whichever way it ends
struct Pipeline {
    AVFormatContext* fmt = nullptr;
    AVPacket* pkt = av_packet_alloc();
    Decode main, extra;     // the stream asked for; a network stream's audio
    ~Pipeline() {
        avformat_close_input(&fmt);
        av_packet_free(&pkt);
    }
};
}  // namespace

static int interrupt_cb(void* p) { return ((std::atomic<bool>*)p)->load() ? 1 : 0; }

// the filter chain, built on the first decoded frame (its size and format known then)
static bool build_graph(Decode& D, const AVFrame* f, std::string& err) {
    D.graph = avfilter_graph_alloc();
    char args[512];
    AVRational tb = D.st->time_base;
    if (D.video) {
        AVRational sar = f->sample_aspect_ratio.num ? f->sample_aspect_ratio : AVRational{1, 1};
        snprintf(args, sizeof args, "video_size=%dx%d:pix_fmt=%d:time_base=%d/%d:pixel_aspect=%d/%d", f->width,
                 f->height, f->format, tb.num, tb.den, sar.num, sar.den);
    } else {
        char layout[128] = "mono";
#if AVM_FF_CH_LAYOUT
        if (f->ch_layout.nb_channels) av_channel_layout_describe(&f->ch_layout, layout, sizeof layout);
#else
        if (f->channel_layout) av_get_channel_layout_string(layout, sizeof layout, f->channels, f->channel_layout);
        else if (f->channels > 1) snprintf(layout, sizeof layout, "%dc", f->channels);
#endif
        snprintf(args, sizeof args, "time_base=%d/%d:sample_rate=%d:sample_fmt=%s:channel_layout=%s", tb.num, tb.den,
                 f->sample_rate, av_get_sample_fmt_name((AVSampleFormat)f->format), layout);
    }
    int r = avfilter_graph_create_filter(&D.src, avfilter_get_by_name(D.video ? "buffer" : "abuffer"), "in", args,
                                         nullptr, D.graph);
    if (r < 0) { err = "filter input: " + av_err(r); return false; }
    r = avfilter_graph_create_filter(&D.sink, avfilter_get_by_name(D.video ? "buffersink" : "abuffersink"), "out",
                                     nullptr, nullptr, D.graph);
    if (r < 0) { err = "filter output: " + av_err(r); return false; }
    AVFilterInOut* outputs = avfilter_inout_alloc();
    AVFilterInOut* inputs = avfilter_inout_alloc();
    outputs->name = av_strdup("in");
    outputs->filter_ctx = D.src;
    inputs->name = av_strdup("out");
    inputs->filter_ctx = D.sink;
    r = avfilter_graph_parse_ptr(D.graph, D.chain.empty() ? (D.video ? "null" : "anull") : D.chain.c_str(), &inputs,
                                 &outputs, nullptr);
    avfilter_inout_free(&inputs);
    avfilter_inout_free(&outputs);
    if (r < 0) { err = "filter \"" + D.chain + "\": " + av_err(r); return false; }
    r = avfilter_graph_config(D.graph, nullptr);
    if (r < 0) { err = "filter setup: " + av_err(r); return false; }
    return true;
}

// light: a network stream's picture, shrunk to the mode's size anyway -- H.264's
// deblocking skipped (unseen once scaled down; about a third of the decode) and two
// threads at most, leaving the cores to the modem
static bool open_decoder(Decode& D, AVFormatContext* fmt, std::string& err, bool light = false) {
    D.st = fmt->streams[D.si];
    const AVCodec* codec = avcodec_find_decoder(D.st->codecpar->codec_id);
    if (!codec) { err = "no decoder"; return false; }
    D.dec = avcodec_alloc_context3(codec);
    avcodec_parameters_to_context(D.dec, D.st->codecpar);
    D.dec->pkt_timebase = D.st->time_base;
    if (light && D.video) {
        D.dec->skip_loop_filter = AVDISCARD_ALL;
        D.dec->thread_count = 2;
    }
    int r = avcodec_open2(D.dec, codec, nullptr);
    if (r < 0) { err = "decoder: " + av_err(r); return false; }
    return true;
}

void Capture::run(CaptureInput in, FrameFn frame, LogFn log, FrameFn audio) {
    register_devices();
    if (in.format == "dshow" && in.video && in.want_w > 0 && !in.reconnect) {
        // a Windows camera: the mode closest to the picture wanted; its default if it refuses that
        std::string note;
        bool tooBig = false;
        auto opts = dshow_pick(in.url, in.want_w, in.want_h, in.want_fps, note, tooBig);
        if (stop_) return;
        if (!opts.empty()) {
            log("[video] camera mode: " + note);
            if (tooBig)
                log("WARNING: the camera's smallest picture is far bigger than AVM needs (" + note +
                    "): it works, but uses more CPU");
            CaptureInput tryIn = in;
            for (const auto& kv : opts) tryIn.options[kv.first] = kv.second;
            if (session(tryIn, frame, log, audio, false, false) || opened_ || stop_) return;
            log("WARNING: the camera refused " + opts["video_size"] + " at " + opts["framerate"] +
                " fps -- trying its default mode instead");
        } else log("[video] camera: " + note);
        session(in, frame, log, audio, false);
        return;
    }
    if (!in.reconnect) { session(in, frame, log, audio, false); return; }
    // a stream: opened again whenever it ends (the sender stopped, the link broke) --
    // a listener waits for the sender to call again
    bool quiet = false;
    while (!stop_) {
        bool got = session(in, frame, log, audio, quiet);
        if (stop_) break;
        if (got) log("Stream ended -- waiting for it again");
        quiet = !got;      // (the same failure, once a second: logged once)
        for (int i = 0; i < (got ? 2 : 10) && !stop_; ++i) av_usleep(100000);   // (back at once after a stream)
    }
}

// one opening of the input, read until it ends; true if it gave any frames
bool Capture::session(const CaptureInput& in, const FrameFn& frame, const LogFn& log, const FrameFn& audio, bool quiet,
                      bool last) {
    Pipeline P;
    opened_ = false;
    const bool camera = in.video && (in.format == "dshow" || in.format == "v4l2");
    auto ff = std::make_unique<FfMessages>();     // FFmpeg's messages until the input is open and decoding
    const AVInputFormat* ifmt = in.format.empty() ? nullptr : av_find_input_format(in.format.c_str());
    if (!in.format.empty() && !ifmt) { log("ERROR: FFmpeg has no \"" + in.format + "\" input"); return false; }
    AVDictionary* opts = nullptr;
    for (const auto& kv : in.options) av_dict_set(&opts, kv.first.c_str(), kv.second.c_str(), 0);
    av_dict_set(&opts, "fflags", "nobuffer", AV_DICT_DONT_OVERWRITE);   // low delay, as the Python sources' ffmpeg
    av_dict_set(&opts, "probesize", "32", AV_DICT_DONT_OVERWRITE);
    P.fmt = avformat_alloc_context();
    P.fmt->interrupt_callback.callback = interrupt_cb;
    P.fmt->interrupt_callback.opaque = &stop_;
    int r = avformat_open_input(&P.fmt, in.url.c_str(), const_cast<AVInputFormat*>(ifmt), &opts);   // (not const before FFmpeg 5)
    av_dict_free(&opts);
    std::string name = in.format.empty() ? in.url : in.format + " \"" + in.url + "\"";
    if (r < 0) {
        P.fmt = nullptr;
        if (!stop_ && !quiet)
            log(std::string(in.reconnect ? "Stream: " : last ? "ERROR: " : "[capture] ") + "could not open " + (camera ? "camera " : "") + name + ": " +
                av_err(r) + (camera ? camera_help(in, *ff) : ff->m.empty() ? std::string() : " -- FFmpeg: " + ff->text()));
        return false;
    }
    opened_ = true;
    avformat_find_stream_info(P.fmt, nullptr);
    std::string err;
    P.main.video = in.video;
    P.main.chain = in.filter;
    P.main.si = av_find_best_stream(P.fmt, in.video ? AVMEDIA_TYPE_VIDEO : AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (P.main.si < 0) {
        log(std::string("ERROR: no ") + (in.video ? "video" : "audio") + " in " + name + (camera ? camera_help(in, *ff) : std::string()));
        return false;
    }
    if (!open_decoder(P.main, P.fmt, err, in.reconnect)) {
        log("ERROR: " + name + ": " + err + (ff->m.empty() ? std::string() : " -- FFmpeg: " + ff->text()));
        return false;
    }
    if (in.with_audio && audio && in.video) {
        P.extra.video = false;
        P.extra.chain = in.audio_filter;
        P.extra.si = av_find_best_stream(P.fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        if (P.extra.si < 0) log("Stream: no audio in " + name);
        else if (!open_decoder(P.extra, P.fmt, err)) { log("Stream audio: " + err); P.extra.si = -1; }
    }
    for (const auto& l : ff->m) log("[capture] FFmpeg: " + l);     // (opened: its notes in the log only)
    ff.reset();
    if (camera && P.main.dec)
        log("[capture] camera gives " + std::to_string(P.main.dec->width) + "x" + std::to_string(P.main.dec->height) + " " +
            (av_get_pix_fmt_name(P.main.dec->pix_fmt) ? av_get_pix_fmt_name(P.main.dec->pix_fmt) : "?") +
            (P.main.dec->codec ? std::string(" (") + P.main.dec->codec->name + ")" : std::string()));
    log(std::string("Capturing ") + (in.video ? "video" : "audio") + (P.extra.si >= 0 ? " and audio" : "") + " from " + name);
    // [latency] a camera: its frame rate, and (below) every 5 s how old its frames are when
    // read -- their V4L2 timestamps (taken as each frame was captured) against the clock
    const bool camAge = in.video && in.format == "v4l2";
    if (camAge) {
        AVRational fr = P.fmt->streams[P.main.si]->avg_frame_rate;
        log("[latency] camera: " + std::to_string(fr.den ? av_q2d(fr) : 0.0).substr(0, 5) + " fps");
    }
    double ageT = -1, ageSum = 0, ageMax = 0;
    int ageN = 0;

    bool got = false;
    int64_t lastPts = AV_NOPTS_VALUE;
    bool firstPkt = false, firstDec = false, firstOut = false, sendErr = false, filtErr = false;   // (once each, in the log)
    double t0_wall = -1, t0_pts = 0;
    while (!stop_) {
        r = av_read_frame(P.fmt, P.pkt);
        if (r == AVERROR(EAGAIN)) { av_usleep(5000); continue; }
        if (r < 0) {
            if (!stop_ && r != AVERROR_EOF) log((in.reconnect ? "Stream ended: " : "Capture ended: ") + av_err(r));
            break;
        }
        Decode* D = P.pkt->stream_index == P.main.si ? &P.main : P.pkt->stream_index == P.extra.si ? &P.extra : nullptr;
        if (!D) { av_packet_unref(P.pkt); continue; }
        if (camAge && D == &P.main && P.pkt->pts != AV_NOPTS_VALUE) {
            // (FFmpeg's V4L2 timestamps: wall-clock, or the monotonic clock as the driver gave them)
            double t = P.pkt->pts * av_q2d(D->st->time_base);
            double age = av_gettime() / 1e6 - t;
            if (age < 0 || age > 60) age = av_gettime_relative() / 1e6 - t;
            if (age >= 0 && age < 60) {
                double now = av_gettime_relative() / 1e6;
                ageSum += age; ageMax = std::max(ageMax, age); ++ageN;
                if (ageT < 0) ageT = now;
                if (now - ageT >= 5) {
                    log("[latency] camera: frames " + std::to_string((int)std::lround(ageSum / ageN * 1e3)) +
                        " ms old on average (max " + std::to_string((int)std::lround(ageMax * 1e3)) + ") when read");
                    ageT = now; ageSum = ageMax = 0; ageN = 0;
                }
            }
        }
        const FrameFn& out = D == &P.main ? frame : audio;
        // a stream's picture from its first keyframe (joined mid-stream: before it, only smears;
        // a test pattern's or camera's raw frames aren't flagged as keyframes)
        if (in.reconnect && in.wait_key && D->video && !D->keyed) {
            if (!(P.pkt->flags & AV_PKT_FLAG_KEY)) { av_packet_unref(P.pkt); continue; }
            D->keyed = true;
        }
        if (D == &P.main && !firstPkt) {
            firstPkt = true;
            log("[capture] first packet: " + std::to_string(P.pkt->size) + " bytes, pts " +
                (P.pkt->pts == AV_NOPTS_VALUE ? std::string("none") : std::to_string(P.pkt->pts)));
        }
        r = avcodec_send_packet(D->dec, P.pkt);
        av_packet_unref(P.pkt);
        if (r < 0 && r != AVERROR(EAGAIN)) {
            if (D == &P.main && !sendErr) { sendErr = true; log("[capture] decoder refused a packet: " + av_err(r)); }
            continue;
        }
        while (!stop_ && avcodec_receive_frame(D->dec, D->raw) == 0) {
            if (D == &P.main && !firstDec) {
                firstDec = true;
                log("[capture] first decoded picture: " + std::to_string(D->raw->width) + "x" + std::to_string(D->raw->height) +
                    " " + (av_get_pix_fmt_name((AVPixelFormat)D->raw->format) ? av_get_pix_fmt_name((AVPixelFormat)D->raw->format) : "?") +
                    ", pts " + (D->raw->pts == AV_NOPTS_VALUE ? std::string("none") : std::to_string(D->raw->pts)));
            }
            if (!D->graph) {
                if (!build_graph(*D, D->raw, err)) { log("ERROR: " + err); return got; }
            }
            // a picture without a timestamp (raw MJPEG: the Pi camera's rpicam-vid) given one --
            // FFmpeg's best guess, else when it was read: the fps filter drops untimed frames
            if (D->raw->pts == AV_NOPTS_VALUE) {
                D->raw->pts = D->raw->best_effort_timestamp;
                if (D->raw->pts == AV_NOPTS_VALUE)
                    D->raw->pts = av_rescale_q(av_gettime_relative(), AVRational{1, 1000000}, D->st->time_base);
            }
            // a live source whose own timestamps are no use (raw MJPEG counts 1 per picture
            // in a 1/1200000 time base: the fps filter saw them all at once and passed none):
            // each picture timed as it arrives, always moving on
            if (in.wall_clock && D == &P.main) {
                int64_t t = av_rescale_q(av_gettime_relative(), AVRational{1, 1000000}, D->st->time_base);
                if (lastPts != AV_NOPTS_VALUE && t <= lastPts) t = lastPts + 1;
                D->raw->pts = lastPts = t;
            }
            // -re: no faster than its own timestamps
            if (in.realtime && D == &P.main && D->raw->pts != AV_NOPTS_VALUE) {
                double t = D->raw->pts * av_q2d(D->st->time_base);
                double now = av_gettime_relative() / 1e6;
                if (t0_wall < 0) { t0_wall = now; t0_pts = t; }
                double wait = (t - t0_pts) - (now - t0_wall);
                if (wait > 0) av_usleep((unsigned)(wait * 1e6));
            }
            int fr = av_buffersrc_add_frame_flags(D->src, D->raw, AV_BUFFERSRC_FLAG_KEEP_REF);
            if (fr < 0) {
                if (D == &P.main && !filtErr) { filtErr = true; log("[capture] filter refused a picture: " + av_err(fr)); }
                av_frame_unref(D->raw);
                continue;
            }
            av_frame_unref(D->raw);
            while (av_buffersink_get_frame(D->sink, D->out) >= 0) {
                if (D == &P.main && !firstOut) {
                    firstOut = true;
                    log("[capture] first picture out of the filters: " + std::to_string(D->out->width) + "x" + std::to_string(D->out->height));
                }
                got = true;
                out(D->out);
                av_frame_unref(D->out);
            }
        }
    }
    return got;
}

std::vector<std::string> Capture::devices(const std::string& format, bool video) {
    register_devices();
    std::vector<std::string> names;
    const AVInputFormat* ifmt = av_find_input_format(format.c_str());
    if (!ifmt) return names;
    AVDeviceInfoList* list = nullptr;
    if (avdevice_list_input_sources(const_cast<AVInputFormat*>(ifmt), nullptr, nullptr, &list) >= 0 && list) {
        for (int i = 0; i < list->nb_devices; ++i) {
            AVDeviceInfo* d = list->devices[i];
#if AVM_FF_MEDIA_TYPES
            bool has_video = false, has_audio = false;
            for (int k = 0; k < d->nb_media_types; ++k) {
                if (d->media_types[k] == AVMEDIA_TYPE_VIDEO) has_video = true;
                if (d->media_types[k] == AVMEDIA_TYPE_AUDIO) has_audio = true;
            }
            if (d->nb_media_types && (video ? !has_video : !has_audio)) continue;
#else
            (void)video;   // FFmpeg 4: no media types -- every device listed
#endif
            // dshow: the friendly name (what "video=NAME" takes); others: the device itself
            names.push_back(format == "dshow" && d->device_description ? d->device_description : d->device_name);
        }
        avdevice_free_list_devices(&list);
    }
    return names;
}

}  // namespace avm
