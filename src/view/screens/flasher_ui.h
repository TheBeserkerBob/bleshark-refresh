/*
 * BLEShark Refresh: guided flasher for the BLEShark Nano.
 * Walks the user through putting the Nano in setup mode, then runs
 * `infishark flash setup` and shows its output so prompts can be answered.
 */

#pragma once

#include "asset_manager.h"
#include "lvgl.h"
#include "mini_term.h"
#include "pty_process.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace view {

class FlasherUi {
public:
    FlasherUi(app::AssetManager& assets, bool& running);
    ~FlasherUi();

    FlasherUi(const FlasherUi&) = delete;
    FlasherUi& operator=(const FlasherUi&) = delete;

    void tick();
    bool on_key(uint32_t key, bool long_pressed);

private:
    enum class State { Guide, Waiting, Holding, Running, Result };
    enum class Job { Flash, Install };

    void build();
    void set_state(State state);
    void show_guide_text(const char* title, const char* body, const char* footer);
    void show_result(const char* title, uint32_t color, const std::string& body, const char* footer);
    bool launch(const std::vector<std::string>& command, const char* header);
    void start_flash();
    void start_install();
    void show_missing();
    void pump_process();
    void finish_flash(int exit_code);
    void finish_install(int exit_code);
    void forward_key(uint32_t key);
    void cancel_flash();

    app::AssetManager& assets_;
    bool& running_;

    State state_ = State::Guide;
    Job job_ = Job::Flash;
    bool missing_tool_ = false;
    bool port_present_at_start_ = false;
    bool cancelled_ = false;
    bool ring_bright_ = true;
    int tick_count_ = 0;
    uint32_t hold_started_ = 0;

    std::string infishark_path_;
    std::string nano_port_;

    platform::PtyProcess process_;
    platform::MiniTerm terminal_;
    std::FILE* log_file_ = nullptr;

    lv_obj_t* root_ = nullptr;
    lv_obj_t* guide_page_ = nullptr;
    lv_obj_t* run_page_ = nullptr;
    lv_obj_t* result_page_ = nullptr;
    lv_obj_t* ring_ = nullptr;
    lv_obj_t* guide_title_ = nullptr;
    lv_obj_t* guide_body_ = nullptr;
    lv_obj_t* guide_footer_ = nullptr;
    lv_obj_t* run_header_ = nullptr;
    lv_obj_t* run_text_ = nullptr;
    lv_obj_t* run_footer_ = nullptr;
    lv_obj_t* result_title_ = nullptr;
    lv_obj_t* result_body_ = nullptr;
    lv_obj_t* result_footer_ = nullptr;
    lv_timer_t* timer_ = nullptr;
};

} // namespace view
