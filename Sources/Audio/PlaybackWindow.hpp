#pragma once
namespace headset {
// A single system sound shouldn't force a route change. After sustained
// output, keep native media controls through pauses and gaps between tracks.
struct PlaybackWindow {
    double started = -1;
    double lastOutput = -1;
    double keepUntil = -1;

    bool update(double now, bool output) {
        if (output) {
            if (started < 0 || now - lastOutput > 2.5) started = now;
            lastOutput = now;
            if (now < keepUntil || now - started >= .75) keepUntil = now + 60;
        } else {
            started = -1;
        }
        return now < keepUntil;
    }
};
}
