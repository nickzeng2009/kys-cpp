#pragma once
#include <cstdio>
#include <deque>
#include <string>

class RunNode;
union SDL_Event;

class McpServer
{
public:
    static McpServer& instance();
    bool start();
    bool enabled() const { return output_ != nullptr; }
    void pump(RunNode* current, bool interactive);
    bool takeEvent(SDL_Event& event);
    void captureFrame();

private:
    FILE* output_ = nullptr;
    std::string input_;
    bool discarding_ = false;
    bool disconnected_ = false;
    bool input_closed_ = false;
    bool initialized_ = false;
    bool ready_ = false;
    int pending_key_ = 0;
    bool pending_down_ = false;
    // 地图行走补丁（2026-11-22）：场景移动轮询 SDL 键盘快照，合成事件驱动不了；
    // hold_ms>0 的方向键改写虚拟手柄状态（VirtualStick 同层），到时自动清零
    int held_button_ = 0;
    uint64_t held_until_ = 0;
    std::deque<std::string> requests_;
    std::string capture_id_;

    void send(const std::string& message);
    void handle(const std::string& message, RunNode* current, bool interactive);
};
