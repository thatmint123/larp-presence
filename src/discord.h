// larp-presence - Discord rich presence for the game, loaded as a mod by larp.
// GPL-3.0-or-later.  See NOTICE.md for the credits this mod carries.
#pragma once

#include <string>

namespace lp {

// Minimal Discord IPC client: the local pipe, the handshake and SET_ACTIVITY.
// No Discord SDK, no external files.
class Discord {
public:
    ~Discord();

    bool connect(const std::string& app_id);
    void close();
    bool connected() const { return pipe_ != nullptr; }

    bool set_activity(const std::string& activity_json);
    bool clear_activity();
    void pump();  // answers pings, notices a closed pipe

private:
    bool open_pipe();
    bool write_frame(int op, const std::string& payload);
    bool read_frame(int& op, std::string& payload, int wait_ms);
    bool await_ready(int wait_ms);

    void* pipe_ = nullptr;
    unsigned long long seq_ = 0;
    std::string app_id_;
};

}  // namespace vp
