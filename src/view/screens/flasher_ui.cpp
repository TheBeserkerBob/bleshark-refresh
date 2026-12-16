/*
 * BLEShark Refresh: guided flasher for the BLEShark Nano.
 */

#include "flasher_ui.h"

#include "flasher_env.h"
#include "linux_input.h"
#include "logo_image.h"
#include "nano_image.h"

#include <string>
#include <vector>

namespace view {
namespace {

constexpr int kScreenW = 320;
constexpr int kScreenH = 170;
constexpr int kTermCols = 42;
constexpr int kTermRows = 8;
constexpr int kHoldMs = 2000;      // keep holding LEFT this long after plugging in
constexpr int kReleaseShowMs = 800; // "let go" message before flashing starts

constexpr uint32_t kBlack = 0x000000;
constexpr uint32_t kWhite = 0xFFFFFF;
constexpr uint32_t kGrey  = 0xB4B4B4;  // hints at the bottom of each screen
constexpr uint32_t kLine  = 0x555555;  // thin divider lines
constexpr uint32_t kRing  = 0x39FF14;  // highlight ring around the LEFT button

constexpr const char* kLogPath = "/tmp/bleshark-refresh.log";

FlasherUi* g_instance = nullptr;

void tick_cb(lv_timer_t*) {
    if (g_instance) {
        g_instance->tick();
    }
}

bool key_cb(uint32_t key, const char*, bool long_pressed, void* user_data) {
    auto* ui = static_cast<FlasherUi*>(user_data);
    return ui && ui->on_key(key, long_pressed);
}

const lv_font_t* ui_font(app::AssetManager& assets, int size) {
    const lv_font_t* font = assets.load_standard_font(static_cast<uint32_t>(size), app::StandardFontWeight::Regular);
    if (font) {
        return font;
    }
    if (size <= 10) {
        return &lv_font_montserrat_10;
    }
    if (size <= 12) {
        return &lv_font_montserrat_12;
    }
    if (size <= 14) {
        return &lv_font_montserrat_14;
    }
    if (size <= 16) {
        return &lv_font_montserrat_16;
    }
    return &lv_font_montserrat_20;
}

lv_obj_t* make_page(lv_obj_t* parent) {
    lv_obj_t* page = lv_obj_create(parent);
    lv_obj_remove_style_all(page);
    lv_obj_set_size(page, kScreenW, kScreenH);
    lv_obj_set_pos(page, 0, 0);
    lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    return page;
}

lv_obj_t* make_label(lv_obj_t* parent, const lv_font_t* font, uint32_t color, int x, int y, int width) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, "");
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_width(label, width);
    return label;
}

void set_label_color(lv_obj_t* label, uint32_t color) {
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
}

void set_hidden(lv_obj_t* obj, bool hidden) {
    if (hidden) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

lv_obj_t* make_line(lv_obj_t* parent, int x, int y, int width) {
    lv_obj_t* line = lv_obj_create(parent);
    lv_obj_remove_style_all(line);
    lv_obj_set_size(line, width, 1);
    lv_obj_set_pos(line, x, y);
    lv_obj_set_style_bg_color(line, lv_color_hex(kLine), 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
    return line;
}

lv_obj_t* make_logo(lv_obj_t* parent, int x, int y) {
    lv_obj_t* logo = lv_image_create(parent);
    lv_image_set_src(logo, logo_image());
    lv_obj_set_pos(logo, x, y);
    return logo;
}

std::string clip_line(const std::string& line, size_t max_chars) {
    if (line.size() <= max_chars) {
        return line;
    }
    return line.substr(0, max_chars - 1) + "~";
}

} // namespace

FlasherUi::FlasherUi(app::AssetManager& assets, bool& running)
    : assets_(assets), running_(running), terminal_(kTermCols, kTermRows) {
    g_instance = this;
    build();
    platform::set_global_key_listener(key_cb, this);
    timer_ = lv_timer_create(tick_cb, 100, nullptr);
    set_state(State::Guide);
}

FlasherUi::~FlasherUi() {
    platform::clear_global_key_listener(key_cb, this);
    if (timer_) {
        lv_timer_delete(timer_);
        timer_ = nullptr;
    }
    if (log_file_) {
        std::fclose(log_file_);
        log_file_ = nullptr;
    }
    if (g_instance == this) {
        g_instance = nullptr;
    }
}

void FlasherUi::build() {
    root_ = lv_obj_create(nullptr);
    lv_obj_remove_style_all(root_);
    lv_obj_set_size(root_, kScreenW, kScreenH);
    lv_obj_set_style_bg_color(root_, lv_color_hex(kBlack), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    const lv_font_t* font_big   = ui_font(assets_, 20);
    const lv_font_t* font_title = ui_font(assets_, 14);
    const lv_font_t* font_body  = ui_font(assets_, 12);
    const lv_font_t* font_small = ui_font(assets_, 10);

    // ---- Guide page: Nano picture with the LEFT button highlighted ----
    guide_page_ = make_page(root_);

    constexpr int kImageX = 6;
    constexpr int kImageY = 3;
    lv_obj_t* picture = lv_image_create(guide_page_);
    lv_image_set_src(picture, nano_image());
    lv_obj_set_pos(picture, kImageX, kImageY);

    constexpr int kRingSize = 26;
    ring_ = lv_obj_create(guide_page_);
    lv_obj_remove_style_all(ring_);
    lv_obj_set_size(ring_, kRingSize, kRingSize);
    lv_obj_set_pos(ring_, kImageX + kNanoLeftButtonX - kRingSize / 2, kImageY + kNanoLeftButtonY - kRingSize / 2);
    lv_obj_set_style_radius(ring_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(ring_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_side(ring_, LV_BORDER_SIDE_FULL, 0);
    lv_obj_set_style_border_width(ring_, 3, 0);
    lv_obj_set_style_border_color(ring_, lv_color_hex(kRing), 0);
    lv_obj_set_style_border_opa(ring_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(ring_, LV_OBJ_FLAG_SCROLLABLE);

    constexpr int kTextX = 126;
    constexpr int kTextW = 188;
    guide_title_  = make_label(guide_page_, font_title, kWhite, kTextX, 10, kTextW - 36);
    make_logo(guide_page_, kScreenW - kLogoSize - 6, 4);
    make_line(guide_page_, kTextX, 38, kTextW);
    guide_body_   = make_label(guide_page_, font_body, kWhite, kTextX, 46, kTextW);
    make_line(guide_page_, kTextX, 146, kTextW);
    guide_footer_ = make_label(guide_page_, font_small, kGrey, kTextX, 152, kTextW);

    // ---- Run page: live output of infishark ----
    run_page_ = make_page(root_);
    run_header_ = make_label(run_page_, font_title, kWhite, 6, 7, 260);
    lv_label_set_text(run_header_, "Flashing the Nano");
    make_logo(run_page_, kScreenW - kLogoSize - 6, 1);
    make_line(run_page_, 6, 31, 308);

    lv_obj_t* text_box = lv_obj_create(run_page_);
    lv_obj_remove_style_all(text_box);
    lv_obj_set_size(text_box, 312, 112);
    lv_obj_set_pos(text_box, 4, 34);
    lv_obj_remove_flag(text_box, LV_OBJ_FLAG_SCROLLABLE);
    run_text_ = make_label(text_box, font_body, kWhite, 0, 0, 312);

    make_line(run_page_, 6, 148, 308);
    run_footer_ = make_label(run_page_, font_small, kGrey, 6, 153, 308);
    lv_label_set_text(run_footer_, "Answer prompts: Y / N / ENTER      Hold ESC: cancel");

    // ---- Result page ----
    result_page_ = make_page(root_);
    result_title_  = make_label(result_page_, font_big, kWhite, 10, 8, 260);
    make_logo(result_page_, kScreenW - kLogoSize - 6, 4);
    make_line(result_page_, 10, 38, 300);
    result_body_   = make_label(result_page_, font_body, kWhite, 10, 46, 300);
    make_line(result_page_, 10, 146, 300);
    result_footer_ = make_label(result_page_, font_small, kGrey, 10, 152, 300);

    lv_screen_load(root_);
}

void FlasherUi::show_guide_text(const char* title, const char* body, const char* footer) {
    lv_label_set_text(guide_title_, title);
    lv_label_set_text(guide_body_, body);
    lv_label_set_text(guide_footer_, footer);
}

void FlasherUi::show_result(const char* title, uint32_t color, const std::string& body, const char* footer) {
    lv_label_set_text(result_title_, title);
    set_label_color(result_title_, color);
    lv_label_set_text(result_body_, body.c_str());
    lv_label_set_text(result_footer_, footer);
}

void FlasherUi::set_state(State state) {
    state_ = state;

    set_hidden(guide_page_, !(state == State::Guide || state == State::Waiting || state == State::Holding));
    set_hidden(run_page_, state != State::Running);
    set_hidden(result_page_, state != State::Result);

    switch (state) {
        case State::Guide:
            infishark_path_ = platform::find_infishark();
            if (infishark_path_.empty()) {
                missing_tool_ = true;
                show_missing();
                set_state(State::Result);
                return;
            }
            missing_tool_ = false;
            set_label_color(guide_title_, kWhite);
            show_guide_text("BLEShark Refresh",
                            "1  Turn the Nano ON\n"
                            "2  HOLD the LEFT button for 2 s\n"
                            "3  Keep holding and plug the\n"
                            "    Nano into the USB port\n"
                            "4  Hold 2 s more, then let go",
                            "ENTER: start      ESC: exit");
            break;
        case State::Waiting:
            port_present_at_start_ = !platform::find_nano_port().empty();
            set_label_color(guide_title_, kWhite);
            if (port_present_at_start_) {
                show_guide_text("UNPLUG THE NANO",
                                "The Nano is already plugged in.\n\nUnplug it, then hold LEFT and plug it back in.",
                                "ESC: back");
            } else {
                show_guide_text("WAITING FOR NANO",
                                "Hold the LEFT button, then plug the Nano into the USB port.",
                                "ESC: back");
            }
            break;
        case State::Holding:
            hold_started_ = lv_tick_get();
            set_label_color(guide_title_, kWhite);
            show_guide_text("NANO FOUND", "KEEP HOLDING LEFT", "");
            break;
        case State::Running:
            break;
        case State::Result:
            break;
    }
}

void FlasherUi::show_missing() {
    show_result("infishark not installed",
                kWhite,
                "This app needs the infishark program.\n\n"
                "Download and install it now from\n"
                "infishark.com? (needs internet)",
                "Y: install now      ESC: exit");
}

void FlasherUi::tick() {
    ++tick_count_;

    if (!lv_obj_has_flag(guide_page_, LV_OBJ_FLAG_HIDDEN) && tick_count_ % 4 == 0) {
        ring_bright_ = !ring_bright_;
        lv_obj_set_style_border_opa(ring_, ring_bright_ ? LV_OPA_COVER : LV_OPA_30, 0);
    }

    switch (state_) {
        case State::Waiting: {
            const std::string port = platform::find_nano_port();
            if (port_present_at_start_) {
                if (port.empty()) {
                    set_state(State::Waiting); // unplugged: start waiting for a fresh plug-in
                }
            } else if (!port.empty()) {
                nano_port_ = port;
                set_state(State::Holding);
            }
            break;
        }
        case State::Holding: {
            if (platform::find_nano_port().empty()) {
                set_state(State::Waiting);
                break;
            }
            const uint32_t elapsed = lv_tick_elaps(hold_started_);
            if (elapsed < static_cast<uint32_t>(kHoldMs)) {
                const int left_tenths = static_cast<int>((kHoldMs - elapsed) / 100);
                lv_label_set_text_fmt(guide_body_, "KEEP HOLDING LEFT\n\n%d.%d s", left_tenths / 10, left_tenths % 10);
            } else if (elapsed < static_cast<uint32_t>(kHoldMs + kReleaseShowMs)) {
                set_label_color(guide_title_, kWhite);
                lv_label_set_text(guide_title_, "LET GO NOW!");
                lv_label_set_text(guide_body_, "Release the LEFT button.\n\nFlashing starts...");
            } else {
                start_flash();
            }
            break;
        }
        case State::Running:
            pump_process();
            break;
        default:
            break;
    }
}

bool FlasherUi::launch(const std::vector<std::string>& command, const char* header) {
    terminal_.clear();
    cancelled_ = false;
    lv_label_set_text(run_text_, "");
    lv_label_set_text(run_header_, header);

    if (log_file_) {
        std::fclose(log_file_);
        log_file_ = nullptr;
    }
    log_file_ = std::fopen(kLogPath, "wb");

    if (!process_.start(command, kTermCols, kTermRows)) {
        return false;
    }
    set_state(State::Running);
    return true;
}

void FlasherUi::start_flash() {
    job_ = Job::Flash;
    if (!launch({infishark_path_, "flash", "setup"}, "Flashing the Nano")) {
        show_result("Could not start", kWhite, "The infishark program would not start.", "ENTER: try again      ESC: exit");
        set_state(State::Result);
    }
}

void FlasherUi::start_install() {
    job_ = Job::Install;
    if (!launch({"sh", "-c", "curl -fsSL https://cdn.infishark.com/install.sh | sh"}, "Installing infishark")) {
        show_result("Could not start", kWhite, "The installer would not start.", "Y: try again      ESC: exit");
        set_state(State::Result);
    }
}

void FlasherUi::pump_process() {
    char buffer[512];
    for (int round = 0; round < 16; ++round) {
        const long count = process_.read_some(buffer, sizeof(buffer));
        if (count <= 0) {
            break;
        }
        terminal_.feed(buffer, static_cast<size_t>(count));
        if (log_file_) {
            std::fwrite(buffer, 1, static_cast<size_t>(count), log_file_);
        }
    }

    int exit_code = 0;
    if (process_.poll_exit(exit_code)) {
        // Collect any output that was still waiting.
        for (int round = 0; round < 64; ++round) {
            const long count = process_.read_some(buffer, sizeof(buffer));
            if (count <= 0) {
                break;
            }
            terminal_.feed(buffer, static_cast<size_t>(count));
            if (log_file_) {
                std::fwrite(buffer, 1, static_cast<size_t>(count), log_file_);
            }
        }
        if (terminal_.consume_dirty()) {
            lv_label_set_text(run_text_, terminal_.render().c_str());
        }
        if (job_ == Job::Install) {
            finish_install(exit_code);
        } else {
            finish_flash(exit_code);
        }
        return;
    }

    if (terminal_.consume_dirty()) {
        lv_label_set_text(run_text_, terminal_.render().c_str());
    }
}

void FlasherUi::finish_flash(int exit_code) {
    if (log_file_) {
        std::fclose(log_file_);
        log_file_ = nullptr;
    }

    if (exit_code == 0 && !cancelled_) {
        show_result("Flash complete!",
                    kWhite,
                    "Unplug the Nano and turn it on.\n\n"
                    "Then open its Settings menu and\n"
                    "choose Update (needs Wi-Fi nearby)\n"
                    "to get the latest firmware.",
                    "ENTER: flash another      ESC: exit");
    } else if (cancelled_) {
        show_result("Cancelled", kWhite, "The flash was stopped.", "ENTER: try again      ESC: exit");
    } else {
        std::string body = "infishark exit code: " + std::to_string(exit_code) + "\n";
        for (const auto& line : terminal_.tail(4)) {
            body += clip_line(line, 44) + "\n";
        }
        body += std::string("Log: ") + kLogPath;
        show_result("Flash failed", kWhite, body, "ENTER: try again      ESC: exit");
    }
    set_state(State::Result);
}

void FlasherUi::finish_install(int exit_code) {
    if (log_file_) {
        std::fclose(log_file_);
        log_file_ = nullptr;
    }

    infishark_path_ = platform::find_infishark();
    if (exit_code == 0 && !cancelled_ && !infishark_path_.empty()) {
        missing_tool_ = false;
        set_state(State::Guide);
        return;
    }

    missing_tool_ = true;
    if (cancelled_) {
        show_result("Cancelled", kWhite, "The install was stopped.", "Y: try again      ESC: exit");
    } else {
        std::string body = "Install failed (code " + std::to_string(exit_code) + ")\n";
        for (const auto& line : terminal_.tail(4)) {
            body += clip_line(line, 44) + "\n";
        }
        body += std::string("Log: ") + kLogPath;
        show_result("Install failed", kWhite, body, "Y: try again      ESC: exit");
    }
    set_state(State::Result);
}

void FlasherUi::cancel_flash() {
    cancelled_ = true;
    process_.terminate();
}

void FlasherUi::forward_key(uint32_t key) {
    switch (key) {
        case 'y':
        case 'Y':
            process_.write_bytes("y", 1);
            break;
        case 'n':
        case 'N':
            process_.write_bytes("n", 1);
            break;
        case ' ':
            process_.write_bytes(" ", 1);
            break;
        case LV_KEY_ENTER:
            process_.write_bytes("\r", 1);
            break;
        case LV_KEY_UP:
            process_.write_bytes("\x1b[A", 3);
            break;
        case LV_KEY_DOWN:
            process_.write_bytes("\x1b[B", 3);
            break;
        case LV_KEY_RIGHT:
            process_.write_bytes("\x1b[C", 3);
            break;
        case LV_KEY_LEFT:
            process_.write_bytes("\x1b[D", 3);
            break;
        default:
            break;
    }
}

bool FlasherUi::on_key(uint32_t key, bool long_pressed) {
    switch (state_) {
        case State::Guide:
            if (key == LV_KEY_ENTER && !long_pressed) {
                set_state(State::Waiting);
            } else if (key == LV_KEY_ESC && !long_pressed) {
                running_ = false;
            }
            return true;
        case State::Waiting:
        case State::Holding:
            if (key == LV_KEY_ESC && !long_pressed) {
                set_state(State::Guide);
            }
            return true;
        case State::Running:
            if (key == LV_KEY_ESC) {
                if (long_pressed) {
                    cancel_flash();
                }
            } else if (!long_pressed) {
                forward_key(key);
            }
            return true;
        case State::Result:
            if (missing_tool_) {
                if ((key == 'y' || key == 'Y') && !long_pressed) {
                    start_install();
                } else if (key == LV_KEY_ESC && !long_pressed) {
                    running_ = false;
                }
                return true;
            }
            if (key == LV_KEY_ENTER && !long_pressed) {
                set_state(State::Guide);
            } else if (key == LV_KEY_ESC && !long_pressed) {
                running_ = false;
            }
            return true;
    }
    return false;
}

} // namespace view
