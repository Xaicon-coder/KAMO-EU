// KAMO's menu window: first-run ROM setup, Play alone, Play online (rooms on the public lobby
// server, or LAN / Direct IP rooms without it, through recomp-ui's lobby backend), Options and
// automatic updates. Drawn with the Dear ImGui copy that recomp-ui already builds into KAMO.

#include "kamo_frontend.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <SDL.h>
// The menu draws with OpenGL 3, or OpenGL ES 2 on Android, as recomp-ui builds Dear ImGui there.
#if defined(__ANDROID__) && !defined(KAMO_GLES2)
#define KAMO_GLES2 1
#endif
#if defined(KAMO_GLES2)
#include <SDL_opengles2.h>
#else
#include <SDL_opengl.h>
#endif

#include "imgui.h"
#include "imgui_internal.h"  // ClearActiveID, ClosePopupToLevel: the gamepad keyboard
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl2.h"
#include "tinyfiledialogs.h"

#include "recomp_launcher.h"
#include "launcher_netplay_seam.h"
#include "launcher_udp_port.h"
#include "recomp_net/host_ice.h"
#include "recomp_net/host_relay.h"
#include "recomp_net/lobby_client.h"

#include "kamo_game.h"
#include "kamo_gpu.h"
#include "kamo_graphics.h"
#include "kamo_kirby.h"
#include "kamo_performance.h"
#include "kamo_settings.h"
#include "kamo_update.h"
#include "kamo_widescreen.h"

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#ifndef KAMO_VERSION
#define KAMO_VERSION "0.0.0"
#endif

// The online log as the player's system writes the path (see online_log).
#if defined(_WIN32)
#define KAMO_ONLINE_LOG "netplay\\online.log"
#else
#define KAMO_ONLINE_LOG "netplay/online.log"
#endif

namespace kamo {
namespace {

// ---- language ----------------------------------------------------------------------------
Language g_language = Language::English;
const char* T(const char* es, const char* en) {
    if (g_language == Language::Spanish) return es;
    const char* own = translated_text(g_language, en);
    return own ? own : en;
}

// The C runtime's environment, which std::getenv reads (SDL_setenv does not reach it on Windows).
void set_env(const char* name, const char* value) {
#if defined(_WIN32)
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}

Language system_language() {
    Language language = Language::English;
#if defined(_WIN32)
    switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
    case LANG_SPANISH: language = Language::Spanish; break;
    case LANG_ITALIAN: language = Language::Italian; break;
    case LANG_FRENCH: language = Language::French; break;
    case LANG_GERMAN: language = Language::German; break;
    default: break;
    }
#else
    // The first of the system's preferred languages (macOS settings, or LANGUAGE / LANG).
    if (SDL_Locale* locales = SDL_GetPreferredLocales()) {
        if (locales[0].language) language_from_code(locales[0].language, language);
        SDL_free(locales);
    }
#endif
    return language;
}

// Marks a KAMO_LANG that KAMO wrote. The menus this process starts after a game inherit both, and
// must still follow a language chosen later in Options.
constexpr const char* kLangByKamo = "KAMO_LANG_BY_KAMO";

// `setting` is the language kept in kamo.ini. The online match draws its banners ("Waiting for
// player 2") in the runtime, which reads KAMO_LANG.
void apply_language(const std::string& setting) {
    g_language = pick_language(std::getenv("KAMO_LANG"), std::getenv(kLangByKamo) != nullptr, setting, system_language());
    const char* forced = std::getenv("KAMO_LANG");
    if (forced && std::strcmp(forced, language_code(g_language)) == 0) return;
    set_env("KAMO_LANG", language_code(g_language));
    set_env(kLangByKamo, "1");
}

// A language picked in Options: it also replaces the KAMO_LANG this KAMO was started with.
void choose_language(const std::string& setting) {
    set_env(kLangByKamo, "1");
    apply_language(setting);
}

// ---- look -------------------------------------------------------------------------------
constexpr ImVec4 rgb(int r, int g, int b, float a = 1.0f) {
    return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a);
}
ImVec4 kBackground = rgb(255, 232, 241);
ImVec4 kInk = rgb(84, 32, 70);
ImVec4 kSoftInk = rgb(150, 92, 128);
ImVec4 kPink = rgb(236, 72, 132);
ImVec4 kPinkHover = rgb(244, 104, 156);
ImVec4 kPinkActive = rgb(206, 46, 108);
ImVec4 kCard = rgb(255, 247, 251);
ImVec4 kGood = rgb(46, 160, 98);
ImVec4 kBad = rgb(214, 54, 72);
ImVec4 kSoft = rgb(255, 214, 231), kSoftHover = rgb(255, 196, 220), kSoftActive = rgb(255, 178, 208);

void apply_style() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 0; s.FrameRounding = 14; s.GrabRounding = 14; s.ChildRounding = 16;
    s.PopupRounding = 14; s.ScrollbarRounding = 12; s.TabRounding = 12;
    s.FramePadding = ImVec2(14, 9); s.ItemSpacing = ImVec2(12, 12); s.WindowPadding = ImVec2(28, 22);
    s.WindowBorderSize = 0; s.ChildBorderSize = 0; s.PopupBorderSize = 0; s.FrameBorderSize = 0;
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = kInk;
    c[ImGuiCol_TextDisabled] = kSoftInk;
    c[ImGuiCol_WindowBg] = kBackground;
    c[ImGuiCol_ChildBg] = kCard;
    c[ImGuiCol_PopupBg] = kCard;
    c[ImGuiCol_ModalWindowDimBg] = rgb(84, 32, 70, 0.35f);
    c[ImGuiCol_FrameBg] = rgb(255, 255, 255);
    c[ImGuiCol_FrameBgHovered] = rgb(255, 240, 246);
    c[ImGuiCol_FrameBgActive] = rgb(255, 228, 239);
    c[ImGuiCol_Button] = kPink;
    c[ImGuiCol_ButtonHovered] = kPinkHover;
    c[ImGuiCol_ButtonActive] = kPinkActive;
    c[ImGuiCol_CheckMark] = kPink;
    c[ImGuiCol_SliderGrab] = kPink;
    c[ImGuiCol_SliderGrabActive] = kPinkActive;
    c[ImGuiCol_Header] = rgb(255, 214, 231);
    c[ImGuiCol_HeaderHovered] = rgb(255, 200, 222);
    c[ImGuiCol_HeaderActive] = rgb(255, 186, 214);
    c[ImGuiCol_TableHeaderBg] = rgb(255, 214, 231);
    c[ImGuiCol_TableRowBg] = rgb(255, 255, 255, 0);
    c[ImGuiCol_TableRowBgAlt] = rgb(255, 236, 244);
    c[ImGuiCol_TableBorderLight] = rgb(255, 214, 231);
    c[ImGuiCol_TableBorderStrong] = rgb(255, 214, 231);
    c[ImGuiCol_Separator] = rgb(246, 190, 214);
    c[ImGuiCol_NavHighlight] = rgb(120, 60, 200);
    c[ImGuiCol_ScrollbarBg] = rgb(255, 255, 255, 0);
    c[ImGuiCol_ScrollbarGrab] = rgb(246, 170, 204);
}

struct Texture { GLuint id = 0; int w = 0, h = 0; };

Texture load_png(const std::filesystem::path& path, bool pixel_art = false) {
    Texture t;
    int n = 0;
    unsigned char* pixels = stbi_load(path.string().c_str(), &t.w, &t.h, &n, 4);
    if (!pixels) return {};
    glGenTextures(1, &t.id);
    glBindTexture(GL_TEXTURE_2D, t.id);
    const GLint filter = pixel_art ? GL_NEAREST : GL_LINEAR;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    // OpenGL ES 2 samples a texture whose sides are not powers of two only when it is clamped.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t.w, t.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    stbi_image_free(pixels);
    return t;
}

void set_window_icon(SDL_Window* window, const std::filesystem::path& path) {
    int w = 0, h = 0, n = 0;
    unsigned char* pixels = stbi_load(path.string().c_str(), &w, &h, &n, 4);
    if (!pixels) return;
    if (SDL_Surface* icon = SDL_CreateRGBSurfaceWithFormatFrom(pixels, w, h, 32, w * 4,
                                                                SDL_PIXELFORMAT_RGBA32)) {
        SDL_SetWindowIcon(window, icon);
        SDL_FreeSurface(icon);
    }
    stbi_image_free(pixels);
}

// The night palette of the pixel-art main menu, used on every screen when that art is present:
// cream text on deep blue and plum, pink actions, gold edges.
GLuint g_plate = 0;  // the menu's button plate texture; 0 keeps the plain buttons

void apply_night_style() {
    kBackground = rgb(23, 50, 93);
    kInk = rgb(255, 249, 223);
    kSoftInk = rgb(190, 176, 236);
    kPink = rgb(240, 60, 137);
    kPinkHover = rgb(255, 96, 164);
    kPinkActive = rgb(255, 128, 186);
    kCard = rgb(36, 25, 66, 0.93f);
    kGood = rgb(123, 227, 160);
    kBad = rgb(255, 122, 138);
    kSoft = rgb(58, 42, 102); kSoftHover = rgb(76, 56, 132); kSoftActive = rgb(46, 33, 80);
    apply_style();
    ImGuiStyle& s = ImGui::GetStyle();
    s.FrameRounding = 6; s.ChildRounding = 6; s.PopupRounding = 6; s.TabRounding = 4;
    s.GrabRounding = 4; s.ScrollbarRounding = 4; s.FrameBorderSize = 1; s.PopupBorderSize = 2;
    ImVec4* c = s.Colors;
    c[ImGuiCol_Border] = rgb(255, 227, 109, 0.55f);
    c[ImGuiCol_FrameBg] = rgb(46, 33, 80);
    c[ImGuiCol_FrameBgHovered] = rgb(58, 42, 102);
    c[ImGuiCol_FrameBgActive] = rgb(69, 48, 122);
    c[ImGuiCol_Header] = rgb(58, 42, 102);
    c[ImGuiCol_HeaderHovered] = rgb(76, 56, 132);
    c[ImGuiCol_HeaderActive] = rgb(240, 60, 137);
    c[ImGuiCol_TableHeaderBg] = rgb(58, 42, 102);
    c[ImGuiCol_TableRowBgAlt] = rgb(255, 255, 255, 0.05f);
    c[ImGuiCol_TableBorderLight] = rgb(90, 70, 144);
    c[ImGuiCol_TableBorderStrong] = rgb(90, 70, 144);
    c[ImGuiCol_Separator] = rgb(90, 70, 144);
    c[ImGuiCol_CheckMark] = rgb(255, 227, 109);
    c[ImGuiCol_SliderGrab] = rgb(240, 60, 137);
    c[ImGuiCol_SliderGrabActive] = rgb(255, 96, 164);
    c[ImGuiCol_Tab] = rgb(46, 33, 80);
    c[ImGuiCol_TabHovered] = rgb(255, 96, 164);
    c[ImGuiCol_TabSelected] = rgb(240, 60, 137);
    c[ImGuiCol_ScrollbarGrab] = rgb(106, 85, 168);
    c[ImGuiCol_ScrollbarGrabHovered] = rgb(130, 108, 196);
    c[ImGuiCol_PopupBg] = rgb(36, 25, 66);
    c[ImGuiCol_ModalWindowDimBg] = rgb(10, 6, 24, 0.6f);
    c[ImGuiCol_NavCursor] = rgb(255, 227, 109);
    c[ImGuiCol_TextSelectedBg] = rgb(240, 60, 137, 0.45f);
}

ImU32 hex(unsigned rgb, int a = 255) { return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, a); }

// The pink plate button of the menu art: hover glow, press, keyboard focus arrow.
bool plate_button(const char* id, const char* label, ImVec2 pos, ImVec2 size, float font_size, bool enabled);

// ---- small widgets ----------------------------------------------------------------------
ImFont* g_title_font = nullptr;
ImFont* g_big_font = nullptr;

float center_x(float width) { return std::max(0.0f, (ImGui::GetContentRegionAvail().x - width) * 0.5f); }

// `width`, or more when the label needs it: some languages say it longer. 0 fits the label already.
float label_width(const char* label, float width) {
    if (width <= 0) return width;
    return std::max(width, ImGui::CalcTextSize(label, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2);
}

// 320, or more when the longest of a list's choices needs it (its arrow is as wide as it is high).
float choices_width(const char* const* names, int count) {
    float widest = 0;
    for (int i = 0; i < count; ++i) widest = std::max(widest, ImGui::CalcTextSize(names[i]).x);
    return std::max(320.0f, widest + ImGui::GetStyle().FramePadding.x * 2 + ImGui::GetFrameHeight());
}

bool big_button(const char* label, float width = 340, bool enabled = true) {
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + center_x(width));
    if (g_plate) {
        const ImVec2 size(width, std::floor(width * 131 / 586));
        ImGui::PushID(label);
        const bool pressed = plate_button("##big", label, ImGui::GetCursorScreenPos(), size, size.y * 0.36f, enabled);
        ImGui::PopID();
        return pressed;
    }
    ImGui::BeginDisabled(!enabled);
    ImGui::PushFont(g_big_font);
    ImGui::PushStyleColor(ImGuiCol_Text, rgb(255, 255, 255));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 28);
    const bool pressed = ImGui::Button(label, ImVec2(width, 58));
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    ImGui::PopFont();
    ImGui::EndDisabled();
    return pressed;
}

bool button(const char* label, float width = 0, bool enabled = true) {
    ImGui::BeginDisabled(!enabled);
    ImGui::PushStyleColor(ImGuiCol_Text, rgb(255, 255, 255));
    const bool pressed = ImGui::Button(label, ImVec2(label_width(label, width), 0));
    ImGui::PopStyleColor();
    ImGui::EndDisabled();
    return pressed;
}

bool soft_button(const char* label, float width = 0) {
    ImGui::PushStyleColor(ImGuiCol_Button, kSoft);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kSoftHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kSoftActive);
    const bool pressed = ImGui::Button(label, ImVec2(label_width(label, width), 0));
    ImGui::PopStyleColor(3);
    return pressed;
}

// The plate of a bottom button: one height for every bottom button; wide enough for its label.
constexpr float kBackH = 41, kBackFont = 18;
float back_plate_width(const char* label) {
    ImFont* f = g_big_font ? g_big_font : ImGui::GetFont();
    const float text_w = f->CalcTextSizeA(kBackFont, FLT_MAX, 0, label).x;
    return std::floor(std::max(kBackH * 586 / 131, text_w + 70));
}

// The last input was a gamepad or the keyboard (not the mouse): a new screen then focuses an item.
bool g_nav_input = false;

// Set before each frame: a popup was open or a text field was being typed in on the last frame.
// B / Esc then closed that popup or field, so they must not also leave the screen.
bool g_nav_busy = false;

// B on a gamepad or Esc on the keyboard: the same as pressing "Back".
bool back_pressed() {
    if (g_nav_busy || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel) ||
        ImGui::IsAnyItemActive())
        return false;
    return ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
}

// "Back" and "Leave room" at the bottom left: a small plate with the menu art.
bool back_button(const char* label, float width) {
    if (!g_plate) return soft_button(label, width);
    ImGui::PushID(label);
    const bool pressed = plate_button("##back", label, ImGui::GetCursorScreenPos(),
                                      ImVec2(back_plate_width(label), kBackH), kBackFont, true);
    ImGui::PopID();
    return pressed;
}

// ---- typing with a gamepad --------------------------------------------------------------
// A gamepad cannot type, so a text field chosen with one (A on the field) opens an on-screen
// keyboard instead: the d-pad or the left stick moves over the keys, A types, X deletes, Y adds a
// space, LB switches capitals, Start is Done and B cancels. The keyboard and the mouse type in
// the field as before. The keyboard is a modal popup drawn by the field itself, so it works in
// popups too (a private room's password).
bool g_pad_input = false;  // the last input came from a gamepad (not the keyboard or the mouse)

struct PadKeyboard {
    char* target = nullptr;  // the buffer of the field being typed into, while the keyboard is open
    std::size_t size = 0;
    bool password = false;
    bool shift = false;
    std::string text;        // what is typed so far; the field gets it on Done
    int drawn_frame = -1;    // the last frame the field drew the keyboard
} g_pad_keyboard;

// The keyboard's keys and buttons. True when Done was chosen this frame.
bool draw_pad_keyboard(const char* title) {
    PadKeyboard& k = g_pad_keyboard;
    bool done = false, cancel = false;
    const auto type = [&](char c) {
        if (k.text.size() + 1 < k.size) k.text.push_back(c);
    };
    const auto erase = [&] { if (!k.text.empty()) k.text.pop_back(); };
    if (title && title[0]) ImGui::TextUnformatted(title);
    {   // the text so far, with a caret
        const std::string shown = (k.password ? std::string(k.text.size(), '*') : k.text) + "_";
        ImGui::PushStyleColor(ImGuiCol_FrameBg, kSoft);
        ImGui::BeginChild("##typed", ImVec2(11 * 50.0f, ImGui::GetFrameHeight() + 8), ImGuiChildFlags_FrameStyle);
        ImGui::TextUnformatted(shown.c_str());
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }
    static const char* const kRows[] = {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm._@", ":/!?#&+'()"};
    const ImVec2 key(46, 40);
    for (int r = 0; r < int(std::size(kRows)); ++r) {
        for (int i = 0; kRows[r][i]; ++i) {
            char c = kRows[r][i];
            if (k.shift && c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            const char label[2] = {c, 0};
            if (i) ImGui::SameLine();
            ImGui::PushID(r * 16 + i);
            if (r == 0 && i == 0 && ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
            if (ImGui::Button(label, key)) type(c);
            ImGui::PopID();
        }
    }
    ImGui::Spacing();
    if (soft_button(k.shift ? T("abc", "abc") : T("ABC", "ABC"), 90)) k.shift = !k.shift;
    ImGui::SameLine();
    if (soft_button(T("Espacio", "Space"), 140)) type(' ');
    ImGui::SameLine();
    if (soft_button(T("Borrar", "Delete"), 100)) erase();
    ImGui::SameLine();
    const char* done_label = T("Listo", "Done");
    if (ImGui::Button(done_label, ImVec2(label_width(done_label, 100), 0))) done = true;
    ImGui::SameLine();
    if (soft_button(T("Cancelar", "Cancel"), 100)) cancel = true;
    ImGui::TextDisabled("%s", T("A: escribir   X: borrar   Y: espacio   LB: mayúsculas   Start: listo   B: cancelar",
                                "A: type   X: delete   Y: space   LB: capitals   Start: done   B: cancel"));
    // Gamepad shortcuts (not repeated while held, except delete).
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceLeft, true)) erase();
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false)) type(' ');
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false)) k.shift = !k.shift;
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadStart, false)) done = true;
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)) cancel = true;
    if (done) std::snprintf(k.target, k.size, "%s", k.text.c_str());
    if (done || cancel) {
        k.target = nullptr;
        ImGui::CloseCurrentPopup();
    }
    return done;
}

// ImGui::InputText(WithHint) that a gamepad can type into (see above). Returns what InputText
// returns, and true when the on-screen keyboard's Done set a new text.
bool text_field(const char* id, const char* hint, char* buf, std::size_t size, ImGuiInputTextFlags flags = 0,
                const char* title = nullptr) {
    bool result = hint ? ImGui::InputTextWithHint(id, hint, buf, size, flags) : ImGui::InputText(id, buf, size, flags);
    ImGui::PushID(id);
    if (ImGui::IsItemActivated() && g_pad_input) {
        ImGui::ClearActiveID();  // no text cursor in the field: the keyboard types
        PadKeyboard& k = g_pad_keyboard;
        k.target = buf;
        k.size = size;
        k.password = (flags & ImGuiInputTextFlags_Password) != 0;
        k.shift = false;
        k.text = buf;
        ImGui::OpenPopup("##pad-keyboard");
    }
    if (g_pad_keyboard.target == buf) {
        g_pad_keyboard.drawn_frame = ImGui::GetFrameCount();
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal("##pad-keyboard", nullptr,
                                   ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar)) {
            if (draw_pad_keyboard(title ? title : hint)) result = true;
            ImGui::EndPopup();
        }
    }
    ImGui::PopID();
    return result;
}

// Before each frame: a keyboard whose field is gone (its screen changed under it) is closed, so an
// unseen modal never blocks the menu.
void drop_lost_pad_keyboard() {
    PadKeyboard& k = g_pad_keyboard;
    if (!k.target || k.drawn_frame >= ImGui::GetFrameCount() - 1) return;
    k.target = nullptr;
    ImGui::ClosePopupToLevel(0, true);
}

// A gold pixel edge with a plum drop shadow around the panel (child window) just ended.
void panel_border() {
    if (!g_plate) return;
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(a.x - 1, a.y + 3), ImVec2(b.x + 5, b.y + 6), hex(0x150c26, 200), 8);
    dl->AddRect(ImVec2(a.x - 3, a.y - 3), ImVec2(b.x + 3, b.y + 3), hex(0xffe36d), 8, 0, 2);
    dl->AddRect(ImVec2(a.x - 5, a.y - 5), ImVec2(b.x + 5, b.y + 5), hex(0x50266d), 9, 0, 2);
}

// The explanation of the control just drawn, shown while it is hovered or selected with a
// gamepad, so the screens stay short.
void hint(const char* text) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) return;
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}

void centered_text(const char* text, ImVec4 color = kInk, float wrap = 620) {
    const float width = std::min(wrap, ImGui::CalcTextSize(text, nullptr, false, wrap).x);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + center_x(width));
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

void heading(const char* text) {
    ImGui::PushFont(g_title_font);
    if (g_plate) {
        const float width = std::min(620.0f, ImGui::CalcTextSize(text).x);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float x = std::floor(p.x + center_x(width));
        ImGui::GetWindowDrawList()->AddText(ImVec2(x + 3, p.y + 3), hex(0x50266d), text);
    }
    centered_text(text, kPinkActive);
    ImGui::PopFont();
    ImGui::Spacing();
}

// ---- network helpers --------------------------------------------------------------------
// The first of 32 UDP ports from `preferred` that nothing on this PC holds (an exclusive bind
// on all interfaces: recomp-ui's probe, the same on every system), else `preferred`.
int free_udp_port(int preferred) {
    const int port = launcher_udp_find_free_port(preferred, 32);
    return port > 0 ? port : preferred;
}

// A private (RFC1918) IPv4 address: the only kind recomp-net's LAN discovery announces.
bool is_private_ipv4(const std::string& ip) {
    unsigned a = 0, b = 0, c = 0, d = 0;
    char extra = 0;
    if (std::sscanf(ip.c_str(), "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra) != 4 || a > 255 || b > 255 || c > 255 ||
        d > 255)
        return false;
    return a == 10 || (a == 172 && b >= 16 && b <= 31) || (a == 192 && b == 168);
}

// The input delay a match starts with (frames), from the host's round trips to its guests.
// It must cover the slowest path an input takes: two seats talk directly (half the round trip);
// with three or four the host relays, so a guest's input reaches another guest through the
// host (half of each round trip, the two slowest, plus a frame for that extra hop). The lobby
// measures through its server, which overstates a direct link: the start errs on the safe
// side and the match's own controller then lowers it within seconds (it raises it as well
// when inputs arrive late). The floor 3 is that controller's own floor.
struct StartDelay { int frames; int path_ms; };
constexpr int kPingUnmeasured = 5000;  // ms; at or above it the lobby has no measurement
constexpr int kRelayDelayMax = 10;     // frames: the most the controller may use for 3-4 seats
StartDelay start_delay(std::vector<int> rtts) {
    constexpr double kFrameMs = 1000.0 / 59.7275;
    // The lobby reports a ping it has not measured yet as a huge value (60000 ms was seen):
    // only plausible round trips count.
    std::erase_if(rtts, [](int r) { return r < 0 || r >= kPingUnmeasured; });
    if (rtts.empty()) return {5, -1};
    std::sort(rtts.rbegin(), rtts.rend());
    const bool hub = rtts.size() >= 2;
    const int path = hub ? (rtts[0] + rtts[1]) / 2 : rtts[0] / 2;
    const int frames = int(std::ceil(path / kFrameMs)) + (hub ? 1 : 0);
    // The lobby's ping runs through its server and overstated a 40 ms link as 175 ms in a real
    // match, which started it at the cap and kept it there: start no higher than 7 and let the
    // controller raise it when inputs really arrive late.
    constexpr int kStartDelayMax = 7;
    return {std::clamp(frames, 3, kStartDelayMax), path};
}

// The match's own delay controller (recomp-net) keeps adjusting the delay while playing. A
// delay fixed in Options turns it off for that match, so the number chosen is the one used.
void set_engine_auto_delay(bool on) {
#if defined(_WIN32)
    _putenv_s("RBE_RB_AUTO_DELAY", on ? "1" : "0");
#else
    setenv("RBE_RB_AUTO_DELAY", on ? "1" : "0", 1);
#endif
}

// ---- the menu ---------------------------------------------------------------------------
enum class Screen { Setup, Menu, Online, Create, Room, Options, Test };

struct Front {
    std::filesystem::path dir;
    gbarecomp::RunOptions* options = nullptr;
    Settings settings;
    bool hqx = false;           // gbarecomp-hqx.dll is next to KAMO.exe: HQ2x-HQ4x are offered
    KeyBinding keys[kButtonCount];
    std::filesystem::path rom;
    Screen screen = Screen::Menu;
    Screen shown = Screen::Setup;  // the screen drawn last frame
    Screen came_from = Screen::Setup;  // the screen before this one
    bool entered = false;  // this screen was just opened with a gamepad or the keyboard: focus an item
    std::string message;        // a short note under the current screen
    bool message_bad = false;
    Updater updater;
    bool update_dismissed = false;  // "Not now" on the update bar: until KAMO opens again
    bool metered = false, metered_known = false;  // Android: asked once, when a new version is found
    PerformanceTest test;
    bool first_test = false;    // a new copy: the performance test runs once, before the main menu
    bool test_from_options = false;
    bool test_settled = false;  // its result was taken into the settings, or waits for a button
    Texture logo;
    // The main menu's pixel art (assets/kamo/menu): title art, lower scene, the side strips that
    // fill a window wider than the art, and the button plate.
    struct MenuArt { Texture hero, scene, wing_left, wing_right, button; } art;
    bool start_game = false;
    bool play_now = false;      // --play: into the game, without waiting on the menu
    bool quit = false;
    int capture_key = -1;       // index into keys while waiting for a key press
    int capture_pad = -1;       // index into kPadButtons while waiting for a gamepad button
    bool pad_release_wait = false;  // a gamepad button was just taken: no navigation until released
    std::string pad[kPadButtonCount];  // gamepad source of each kPadButtons entry (input.ini)

    // online
    const RecompLauncherCNetplayCallbacks* np = nullptr;
    std::string lobby_version;
    Uint32 next_list = 0;
    char name[25] = {};
    char room_name[64] = {};
    char password[64] = {};
    char join_password[64] = {};
    bool room_private = false;
    int room_players = 4;
    std::string joining_id;
    Uint32 bar_since = 0;       // update bar: when it slid in
    Uint32 bar_hide_at = 0;     // update bar: when it starts sliding away (0 = stays)
    Uint32 ready_since = 0;     // the installer checked out at this time
    bool auto_update = false;   // the download started by itself once
    bool install_failed = false;
    Uint32 waiting_since = 0;   // when the Room screen began waiting for the server
    bool create_sent = false;   // a create is on its way: the room exists before in_lobby says so
    std::string room_title;
    std::string relay_seen;     // last connection status written to the online log
    int logged_count = -1;      // last player count written to the online log
    bool logged_in_room = false;
    char chat_line[200] = {};
    std::map<std::string, std::uint32_t> kirby_colors;  // the room's colours, by display name
    int color_sent_count = -1;                          // player count when ours was last sent
    std::uint32_t color_sent = 0;
    int color_repeats = 0;      // LAN rooms: repeats of ours still due, the next at color_repeat_at
    Uint32 color_repeat_at = 0;
    std::string kirby_override; // KAMO_KIRBY_COLOR ("original" or RRGGBB); never saved
    std::uint32_t chat_seen = 0;   // seq of the newest chat line shown, to scroll to new ones

    // LAN / Direct IP rooms (no lobby server, no sign-in)
    bool lan = false;           // Play online lists LAN rooms, not Internet rooms
    bool lan_ready = false;     // "I'm ready" in a LAN room, announced through the launch gate
    char lan_host[64] = {};     // Join by address: ip[:port]
    char lan_password[64] = {};
    std::string lan_endpoint;   // the room's address: where this PC hosts it, or the host's
    std::vector<std::string> lan_addresses;  // this PC's addresses when it created the room
};

// Just after an item: give it the gamepad/keyboard focus when `when` and the screen was just opened.
void focus_on_enter(Front& f, bool when = true) {
    if (!f.entered || !when) return;
    ImGui::SetKeyboardFocusHere(-1);
    f.entered = false;
}

void note(Front& f, std::string text, bool bad = false) { f.message = std::move(text); f.message_bad = bad; }

void draw_message(Front& f) {
    if (f.message.empty()) return;
    ImGui::Spacing();
    centered_text(f.message.c_str(), f.message_bad ? kBad : kGood);
}

void pick_rom(Front& f) {
#if defined(__ANDROID__)
    // No file dialog here: the app's first screen imports the ROM.
    note(f, T("En Android la ROM se elige en la primera pantalla de KAMO.",
              "On Android the ROM is chosen on KAMO's first screen."));
    return;
#endif
    const char* patterns[] = {"*.gba", "*.GBA"};
    const char* picked = tinyfd_openFileDialog(T("Elige tu ROM de Kirby & The Amazing Mirror",
                                                 "Choose your Kirby & The Amazing Mirror ROM"),
                                               "", 2, patterns, "GBA ROM (*.gba)", 0);
    if (!picked) return;
    const auto path = std::filesystem::u8path(picked);
    const auto problem = check_rom(path);
    if (problem.empty()) {
        f.rom = path;
        save_rom_path(f.dir, path);
        note(f, T("ROM verificada. ¡Todo listo!", "ROM verified. All set!"));
        if (f.screen == Screen::Setup) f.screen = Screen::Menu;
    } else if (problem == "wrong-rom") {
        note(f, T("Ese archivo no es Kirby & The Amazing Mirror (Europe). KAMO solo funciona con esa versión.",
                  "That file is not Kirby & The Amazing Mirror (Europe). KAMO only works with that version."), true);
    } else {
        note(f, T("No se pudo leer ese archivo.", "That file could not be read."), true);
    }
}

void draw_logo(Front& f, float max_width) {
    if (!f.logo.id) { heading("KAMO"); return; }
    const float w = std::min(max_width, float(f.logo.w));
    const float h = w * f.logo.h / f.logo.w;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + center_x(w));
    ImGui::Image(static_cast<ImTextureID>(f.logo.id), ImVec2(w, h));
    centered_text("Kirby & The Amazing Mirror + Online", kSoftInk);
}

// ---- screens ----------------------------------------------------------------------------
void draw_update_bar(Front& f);
void screen_menu_plain(Front& f);

void screen_setup(Front& f) {
    ImGui::Dummy(ImVec2(0, 20));
    draw_logo(f, 360);
    ImGui::Dummy(ImVec2(0, 16));
    heading(T("¡Bienvenido!", "Welcome!"));
    centered_text(T("Para jugar necesitas tu propia copia de Kirby & The Amazing Mirror (Europe). "
                    "Elígela una sola vez y KAMO la recordará.",
                    "To play you need your own copy of Kirby & The Amazing Mirror (Europe). "
                    "Choose it once and KAMO will remember it."));
    ImGui::Dummy(ImVec2(0, 16));
    if (big_button(T("Elegir mi ROM", "Choose my ROM"))) pick_rom(f);
    draw_message(f);
    ImGui::Dummy(ImVec2(0, 16));
    centered_text(T("KAMO no incluye el juego. Solo se acepta el archivo .gba de la versión europea.",
                    "KAMO does not include the game. Only the European .gba file is accepted."), kSoftInk);
    draw_update_bar(f);
}

// ---- update bar ---------------------------------------------------------------------------
// A pixel-art bar along the bottom of the menu that follows the updater: checking, downloading,
// verifying, installing. Its mascot is an original pink puffball drawn here pixel by pixel, not
// a sprite from the game. Two frames: standing and mid-step.
constexpr int kPuffSize = 16;
const char* const kPuff[2][kPuffSize] = {
    {"................", "......kkkk......", "....kkppppkk....", "...klpppppppk...",
     "..klpwppppwppk..", ".kplpbppppbpppk.", ".kpppbppppbpppk.", "kppppppppppppppk",
     "kppccppppppccppk", "kppppppkkppppppk", "kppppppppppppppk", ".kppppppppppppk.",
     ".kppppppppppppk.", "..kkppppppppkk..", "..rrrrkkkkrrrr..", ".RRRRRR..RRRRRR."},
    {"......kkkk......", "....kkppppkk....", "...klpppppppk...", "..klpwppppwppk..",
     ".kplpbppppbpppk.", ".kpppbppppbpppk.", "kppppppppppppppk", "kppccppppppccppk",
     "kppppppkkppppppk", "kppppppppppppppk", ".kppppppppppppk.", ".kppppppppppppk.",
     "..kkppppppppkk..", "...rrrrkkkkrrr..", "..RRRRR...RRRR..", "................"},
};

ImU32 puff_color(char c) {
    switch (c) {
    case 'k': return IM_COL32(84, 32, 70, 255);     // outline
    case 'p': return IM_COL32(255, 160, 196, 255);  // body
    case 'l': return IM_COL32(255, 222, 236, 255);  // shine
    case 'c': return IM_COL32(244, 96, 150, 255);   // cheeks
    case 'w': return IM_COL32(255, 255, 255, 255);  // eye glint
    case 'b': return IM_COL32(40, 28, 96, 255);     // eyes
    case 'r': return IM_COL32(226, 40, 72, 255);    // feet
    case 'R': return IM_COL32(168, 22, 52, 255);    // feet, shade
    default: return 0;
    }
}

void draw_puff(ImDrawList* dl, ImVec2 at, float px, int frame, bool flip) {
    for (int y = 0; y < kPuffSize; ++y)
        for (int x = 0; x < kPuffSize; ++x) {
            const ImU32 c = puff_color(kPuff[frame][y][flip ? kPuffSize - 1 - x : x]);
            if (!c) continue;
            const ImVec2 a(std::floor(at.x + x * px), std::floor(at.y + y * px));
            dl->AddRectFilled(a, ImVec2(a.x + px, a.y + px), c);
        }
}

// A four-point pixel star.
void draw_star(ImDrawList* dl, ImVec2 c, float px, ImU32 color) {
    c = ImVec2(std::floor(c.x), std::floor(c.y));
    dl->AddRectFilled(ImVec2(c.x - px * 0.5f, c.y - px * 1.5f), ImVec2(c.x + px * 0.5f, c.y + px * 1.5f), color);
    dl->AddRectFilled(ImVec2(c.x - px * 1.5f, c.y - px * 0.5f), ImVec2(c.x + px * 1.5f, c.y + px * 0.5f), color);
}

ImU32 mix(ImU32 a, ImU32 b, float t) {
    const ImVec4 x = ImGui::ColorConvertU32ToFloat4(a), y = ImGui::ColorConvertU32ToFloat4(b);
    return ImGui::ColorConvertFloat4ToU32(ImVec4(x.x + (y.x - x.x) * t, x.y + (y.y - x.y) * t,
                                                 x.z + (y.z - x.z) * t, x.w + (y.w - x.w) * t));
}

void draw_update_bar(Front& f) {
    using S = Updater::State;
    if (!f.updater.started()) return;
    const Uint32 now = SDL_GetTicks();
    const S state = f.updater.state();
    const auto info = f.updater.info();
    const bool can_install = f.updater.can_self_update();
    if (!f.bar_since) f.bar_since = now;

    // A newer release was found: KAMO updates by itself, unless the player asked to decide or pays
    // for the network by the megabyte (a phone's mobile data).
    if (state == S::Available && !f.metered_known) { f.metered = f.updater.metered(); f.metered_known = true; }
    const bool asks = f.settings.ask_updates || f.metered;
    if (state == S::Available && can_install && !f.auto_update && !asks) {
        f.auto_update = true;
        f.updater.download();
    }
    // Up to date, or the check failed: say so for a moment, then the bar slides away.
    const bool dismissed = state == S::Available && f.update_dismissed;
    const bool settles = dismissed || state == S::UpToDate || (state == S::Failed && !f.updater.download_failed());
    if (!settles) f.bar_hide_at = 0;
    else if (!f.bar_hide_at) f.bar_hide_at = now + (dismissed ? 0 : state == S::UpToDate ? 2200 : 4500);
    float slide = std::min(1.0f, float(now - f.bar_since) / 280.0f);
    if (f.bar_hide_at && now > f.bar_hide_at)
        slide = 1.0f - std::min(1.0f, float(now - f.bar_hide_at) / 280.0f);
    if (slide <= 0) return;
    slide = 1 - (1 - slide) * (1 - slide);

    // The installer runs a moment after it checks out, so the player sees it happen.
    if (state == S::Ready && !f.install_failed) {
        if (!f.ready_since) f.ready_since = now;
        else if (now - f.ready_since > 1400) {
            if (!f.updater.launch_installer()) f.install_failed = true;
#if !defined(__ANDROID__)
            else { f.quit = true; return; }
#endif
            f.ready_since = 0;
        }
    }
    // Android asks the player before it installs; KAMO stays open until they accept.
    if (state == S::Installing && f.updater.install_declined()) f.update_dismissed = true;

    // Fixed colours: the bar is light pink on every theme.
    const ImU32 ink = IM_COL32(84, 32, 70, 255);
    const ImU32 bad = IM_COL32(214, 54, 72, 255);
    const ImU32 good = IM_COL32(46, 160, 98, 255);
    const ImU32 pink = IM_COL32(236, 72, 132, 255);
    const ImU32 pink_dark = IM_COL32(206, 46, 108, 255);
    const ImU32 pale = IM_COL32(255, 247, 251, 255);
    const ImU32 gold = IM_COL32(255, 200, 40, 255);

    std::string text;
    ImU32 text_color = ink;
    const char* action = nullptr;  // a button on the right, when the player has something to do
    const std::string dots((now / 350) % 4, '.');
    switch (state) {
    case S::Checking:
        text = std::string(T("Validando actualización", "Checking for updates")) + dots;
        break;
    case S::UpToDate:
        text = std::string(T("¡KAMO está al día! ", "KAMO is up to date! ")) + "v" KAMO_VERSION;
        text_color = good;
        break;
    case S::Available:
        if (can_install && !asks) {
            text = std::string(T("¡Versión nueva encontrada! ", "New version found! ")) + info.version;
        } else if (can_install) {
            text = std::string(T("Nueva versión ", "New version ")) + info.version + T(" disponible", " available");
            action = T("Actualizar", "Update");
        } else {
            text = std::string(T("Nueva versión ", "New version ")) + info.version + T(" disponible", " available");
            action = T("Descargar", "Download");
        }
        break;
    case S::Downloading:
        text = std::string(T("Actualizando a la ", "Updating to ")) + info.version + "... " +
               std::to_string(f.updater.progress()) + "%";
        break;
    case S::Verifying:
        text = std::string(T("Comprobando la descarga", "Verifying the download")) + dots;
        break;
    case S::Ready:
        if (f.install_failed) {
            text = T("No se pudo instalar la actualización.", "The update could not be installed.");
            text_color = bad;
            action = T("Abrir página", "Open page");
        } else {
            text = std::string(T("¡Listo! Instalando ", "Done! Installing ")) + info.version +
                   T(", KAMO se abrirá solo", ", KAMO will reopen by itself");
            text_color = good;
        }
        break;
    case S::Installing:
        text = T("Confirma la actualización en el aviso de Android", "Confirm the update in Android's prompt");
        action = T("Ahora no", "Not now");
        break;
    case S::Failed:
        if (f.updater.download_failed()) {
            text = std::string(T("No se pudo actualizar: ", "Could not update: ")) + f.updater.error();
            action = T("Reintentar", "Try again");
        } else {
            text = T("No se pudo validar la actualización.", "Could not check for updates.");
        }
        text_color = bad;
        break;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 wp = ImGui::GetWindowPos();
    const float W = ImGui::GetWindowWidth(), bar_h = 92;
    const float x0 = wp.x, y0 = wp.y + ImGui::GetWindowHeight() - bar_h * slide;
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + W, y0 + bar_h), IM_COL32(255, 214, 231, 255));
    // Checkered pixel border that scrolls along the top.
    const float cell = 4;
    const int shift = int(now / 140);
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i * cell < W; ++i) {
            const bool dark = ((i + row + shift) & 1) != 0;
            dl->AddRectFilled(ImVec2(x0 + i * cell, y0 + row * cell),
                              ImVec2(x0 + (i + 1) * cell, y0 + (row + 1) * cell), dark ? pink_dark : pink);
        }

    // Text with a one-pixel-art drop shadow.
    ImFont* font = g_big_font ? g_big_font : ImGui::GetFont();
    const float font_size = 24;
    dl->AddText(font, font_size, ImVec2(x0 + 26, y0 + 14), IM_COL32(255, 255, 255, 255), text.c_str());
    dl->AddText(font, font_size, ImVec2(x0 + 24, y0 + 12), text_color, text.c_str());

    // The track: a row of pixel blocks.
    const float tx = x0 + 24, tw = W - 48, ty = y0 + 70, th = 12;
    dl->AddRectFilled(ImVec2(tx - 3, ty - 3), ImVec2(tx + tw + 3, ty + th + 3), ink);
    dl->AddRectFilled(ImVec2(tx, ty), ImVec2(tx + tw, ty + th), pale);
    const float bw = 10, gap = 3;
    const int blocks = std::max(1, int((tw - gap) / (bw + gap)));
    const float step = (tw - gap) / blocks;
    const float px = 2, puff = kPuffSize * px;
    const float track_end = std::max(0.0f, tw - puff);

    float sx = 0, hop = 0;   // mascot position along the track, height above it
    int frame = 0;
    bool flip = false, stars = false;
    int lit = 0;             // blocks filled from the left
    float scan = -100;       // block index the scanning light is on
    switch (state) {
    case S::Checking: {
        const float t = float(now % 3000) / 1500.0f;  // walks across and back
        flip = t >= 1;
        sx = (t < 1 ? t : 2 - t) * track_end;
        frame = (now / 150) % 2;
        scan = (sx + puff / 2) / step;
        break;
    }
    case S::Downloading: {
        lit = blocks * f.updater.progress() / 100;
        sx = std::clamp(lit * step - puff / 2, 0.0f, track_end);
        frame = (now / 90) % 2;   // running
        break;
    }
    case S::Verifying:
        lit = blocks;
        scan = float((now / 40) % unsigned(blocks + 8));
        sx = track_end;
        hop = std::fabs(std::sin(now / 160.0f)) * 5;
        break;
    case S::UpToDate:
    case S::Ready:
    case S::Installing:
        lit = blocks;
        sx = track_end;
        hop = std::fabs(std::sin(now / 130.0f)) * (state == S::Ready ? 12.0f : 6.0f);
        frame = hop > 3 ? 1 : 0;
        stars = !f.install_failed;
        break;
    case S::Available:
        sx = 0;
        hop = std::fabs(std::sin(now / 200.0f)) * 4;
        break;
    case S::Failed:
        sx = 0;
        break;
    }
    for (int i = 0; i < blocks; ++i) {
        const float bx = tx + gap + i * step;
        ImU32 c = IM_COL32(246, 200, 220, 255);
        if (i < lit) c = state == S::UpToDate ? good : pink;
        const float glow = 1.0f - std::min(1.0f, std::fabs(i - scan) / 4.0f);
        if (glow > 0) c = mix(c, i < lit ? IM_COL32(255, 255, 255, 255) : pink_dark, glow);
        if (state == S::Failed) c = IM_COL32(236, 200, 212, 255);
        dl->AddRectFilled(ImVec2(std::floor(bx), ty + 2), ImVec2(std::floor(bx + step - gap), ty + th - 2), c);
    }
    const ImVec2 at(tx + sx, ty - 3 - puff - std::floor(hop));
    draw_puff(dl, at, px, frame, flip);
    if (stars) {
        const ImVec2 spots[3] = {{-10, 6}, {puff + 8, 2}, {puff / 2, -10}};
        for (int k = 0; k < 3; ++k)
            if (((now / 160) + unsigned(k)) % 3 != 0)
                draw_star(dl, ImVec2(at.x + spots[k].x, at.y + spots[k].y), 2, k == 1 ? gold : IM_COL32(255, 255, 255, 255));
    }

    if (action) {
        const float bwid = 180;
        ImGui::SetCursorScreenPos(ImVec2(x0 + W - 24 - bwid, y0 + 14));
        if (button(action, bwid)) {
            if (state == S::Failed) { f.bar_since = now; f.updater.retry(); }
            else if (state == S::Available && can_install) f.updater.download();
            else if (state == S::Installing) { f.updater.abandon_install(); f.update_dismissed = true; }
            else f.updater.open_release_page();
        }
        if (state == S::Available) {
            const float later = 150;
            ImGui::SetCursorScreenPos(ImVec2(x0 + W - 24 - bwid - 12 - later, y0 + 14));
            if (soft_button(T("Ahora no", "Not now"), later)) f.update_dismissed = true;
        }
    }
}

// ---- online log -------------------------------------------------------------------------
// netplay/online.log next to KAMO.exe records what a room and its match launch did (room,
// players, connection status, the route the match took, every error code), so a failed online
// start can be explained afterwards. Each line also goes to stderr. Over 512 KB the log moves
// to online.old.log. Public addresses are shortened to their last number.
std::filesystem::path g_online_log;

std::string short_endpoint(const std::string& endpoint) {
    const auto colon = endpoint.rfind(':');
    const std::string host = endpoint.substr(0, colon);
    if (host.empty() || host == "0.0.0.0" || host == "127.0.0.1" || host.rfind("192.168.", 0) == 0 ||
        host.rfind("10.", 0) == 0)
        return endpoint.empty() ? "-" : endpoint;
    const auto dot = host.rfind('.');
    return "x.x.x" + (dot == std::string::npos ? std::string(".?") : host.substr(dot)) +
           (colon == std::string::npos ? "" : endpoint.substr(colon));
}

void online_log(const char* fmt, ...) {
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    std::fprintf(stderr, "KAMO online: %s\n", line);
    if (g_online_log.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(g_online_log.parent_path(), ec);
    const auto size = std::filesystem::file_size(g_online_log, ec);
    if (!ec && size > 512 * 1024) {
        auto old = g_online_log;
        old.replace_filename("online.old.log");
        std::filesystem::rename(g_online_log, old, ec);
    }
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &tm);
    std::ofstream(g_online_log, std::ios::app) << stamp << "  " << line << "\n";
}

const char* transport_name(gbarecomp::GbaNetplayTransport t) {
    switch (t) {
    case gbarecomp::GbaNetplayTransport::Relay: return "server relay";
    case gbarecomp::GbaNetplayTransport::Pair: return "direct pair";
    case gbarecomp::GbaNetplayTransport::Hub: return "host hub (this PC carries the match)";
    case gbarecomp::GbaNetplayTransport::HubGuest: return "guest of the host hub";
    case gbarecomp::GbaNetplayTransport::IceHub: return "host hub over ICE (this PC carries the match, no port)";
    case gbarecomp::GbaNetplayTransport::IceGuest: return "guest of the host hub over ICE";
    }
    return "?";
}

// Also leaves a room whose create the server has not answered yet: the leave reaches the
// server after the create, so the room is closed instead of staying listed with no host.
void leave_room(Front& f) {
    if (!f.np || !f.np->leave) return;
    if (f.create_sent || (f.np->in_lobby && f.np->in_lobby(f.np->ctx))) {
        online_log("left the room");
        f.np->leave(f.np->ctx);
    }
    f.create_sent = false;
    f.logged_in_room = false;
    f.logged_count = -1;
    f.kirby_colors.clear();
    f.color_sent_count = -1;
    f.color_repeats = 0;
    f.relay_seen.clear();
    f.lan_ready = false;
    f.lan_endpoint.clear();
}

// ---- main menu --------------------------------------------------------------------------
// The pixel-art title screen. Layout follows the design (a 1182x1330 stage): the stage keeps
// its aspect, centred, at most as wide as the window; the side strips stretch over what is left.
// Over a sky gradient: the title art on top, the lower scene from 46% down, and four buttons
// (plate image + text) in a column at 25.4% / 47% of the stage, 49.6% wide.
constexpr float kStageW = 1182, kStageH = 1330;

void sky_gradient(ImDrawList* dl, ImVec2 a, ImVec2 b) {
    // #17325d until 45%, #403169 at 78%, #ff681e at the bottom.
    const float h = b.y - a.y;
    const float y45 = a.y + h * 0.45f, y78 = a.y + h * 0.78f;
    dl->AddRectFilled(a, ImVec2(b.x, y45), hex(0x17325d));
    dl->AddRectFilledMultiColor(ImVec2(a.x, y45), ImVec2(b.x, y78), hex(0x17325d), hex(0x17325d), hex(0x403169), hex(0x403169));
    dl->AddRectFilledMultiColor(ImVec2(a.x, y78), b, hex(0x403169), hex(0x403169), hex(0xff681e), hex(0xff681e));
}

// One menu button: the plate image with the label, hover glow, press and keyboard focus.
bool plate_button(const char* id, const char* label, ImVec2 pos, ImVec2 size, float font_size, bool enabled) {
    ImGui::SetCursorScreenPos(pos);
    // EnableNav: an InvisibleButton is skipped by gamepad and keyboard navigation otherwise.
    const bool pressed = ImGui::InvisibleButton(id, size, ImGuiButtonFlags_EnableNav) && enabled;
    const bool hovered = enabled && ImGui::IsItemHovered();
    const bool held = enabled && ImGui::IsItemActive();
    const bool focused = enabled && ImGui::IsItemFocused() && ImGui::GetIO().NavVisible;
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // hover/focus: a little to the right and 2.5% bigger; held: 2 px down and 2% smaller.
    float scale = 1, dx = 0, dy = 0;
    if (held) { scale = 0.98f; dy = 2; }
    else if (hovered || focused) { scale = 1.025f; dx = 2; }
    const ImVec2 c(pos.x + size.x / 2 + dx, pos.y + size.y / 2 + dy);
    const ImVec2 a(std::floor(c.x - size.x * scale / 2), std::floor(c.y - size.y * scale / 2));
    const ImVec2 b(std::floor(c.x + size.x * scale / 2), std::floor(c.y + size.y * scale / 2));
    const float round = (b.y - a.y) * 0.32f;

    if ((hovered || focused) && !held)  // warm glow behind the plate
        for (int i = 3; i >= 1; --i)
            dl->AddRectFilled(ImVec2(a.x - i * 2.0f, a.y - i * 2.0f), ImVec2(b.x + i * 2.0f, b.y + i * 2.0f),
                              hex(0xffd94d, 26), round + i * 2.0f);
    ImU32 tint = IM_COL32_WHITE;
    if (!enabled) tint = IM_COL32(150, 140, 160, 210);
    else if (held) tint = IM_COL32(230, 230, 230, 255);
    dl->AddImage(static_cast<ImTextureID>(g_plate), a, b, ImVec2(0, 0), ImVec2(1, 1), tint);
    if ((hovered || focused) && !held) {  // brighter plate
        const float in = (b.y - a.y) * 0.14f;
        dl->AddRectFilled(ImVec2(a.x + in, a.y + in), ImVec2(b.x - in, b.y - in), IM_COL32(255, 255, 255, 34), round * 0.7f);
    }

    // The label: white with a plum shadow, centred a little above the middle (the plate's lip).
    ImFont* font = g_big_font ? g_big_font : ImGui::GetFont();
    float fs = font_size * scale;
    ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0, label);
    if (const float room = (b.x - a.x) * 0.88f; ts.x > room) {  // a long label is drawn smaller, inside the plate
        fs *= room / ts.x;
        ts = font->CalcTextSizeA(fs, FLT_MAX, 0, label);
    }
    const ImVec2 at(std::floor(c.x - ts.x / 2), std::floor(c.y - ts.y / 2 - (b.y - a.y) * 0.04f));
    dl->AddText(font, fs, ImVec2(at.x + fs * 0.09f, at.y + fs * 0.13f), hex(0x98266a), label);
    dl->AddText(font, fs, at, enabled ? IM_COL32_WHITE : IM_COL32(235, 225, 240, 255), label);

    if (focused) {  // keyboard / gamepad focus: a yellow arrow to the left
        const float s = fs * 0.55f, x = a.x - size.x * 0.07f, y = c.y;
        dl->AddTriangleFilled(ImVec2(x + 2, y - s / 2 + 2), ImVec2(x + 2, y + s / 2 + 2), ImVec2(x + s + 2, y + 2), hex(0x50266d));
        dl->AddTriangleFilled(ImVec2(x, y - s / 2), ImVec2(x, y + s / 2), ImVec2(x + s, y), hex(0xfff29b));
    }
    return pressed;
}

bool menu_art_ready(const Front& f) {
    return f.art.hero.id && f.art.scene.id && f.art.button.id;
}

void screen_menu(Front& f) {
    if (!menu_art_ready(f)) { screen_menu_plain(f); return; }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 wp = ImGui::GetWindowPos();
    const float W = ImGui::GetWindowWidth(), H = ImGui::GetWindowHeight();
    sky_gradient(dl, wp, ImVec2(wp.x + W, wp.y + H));

    const float sw = std::floor(std::min(W, H * kStageW / kStageH)), sh = std::floor(sw * kStageH / kStageW);
    const float sx = std::floor(wp.x + (W - sw) / 2), sy = std::floor(wp.y + (H - sh) / 2);
    if (sx > wp.x + 1) {  // side strips, stretched like the design's wings
        if (f.art.wing_left.id)
            dl->AddImage(static_cast<ImTextureID>(f.art.wing_left.id), ImVec2(wp.x, wp.y), ImVec2(sx, wp.y + H));
        if (f.art.wing_right.id)
            dl->AddImage(static_cast<ImTextureID>(f.art.wing_right.id), ImVec2(sx + sw, wp.y), ImVec2(wp.x + W, wp.y + H));
    }
    const float scene_top = std::floor(sy + sh * 0.46015f);
    dl->AddImage(static_cast<ImTextureID>(f.art.scene.id), ImVec2(sx, scene_top), ImVec2(sx + sw, sy + sh));
    const float hero_h = std::floor(sw * f.art.hero.h / std::max(1, f.art.hero.w));
    dl->AddImage(static_cast<ImTextureID>(f.art.hero.id), ImVec2(sx, sy), ImVec2(sx + sw, sy + hero_h));

    // While an update downloads and installs, the game waits: it would be replaced under it.
    const bool updating = f.updater.busy() && !f.install_failed;
    const ImVec2 bsize(std::floor(sw * 0.4958f), std::floor(sw * 0.4958f * 131 / 586));
    const float gap = std::max(1.0f, std::floor(sw * 0.0024f));
    const float font_size = std::max(16.0f, sw * 0.05f);
    float by = std::floor(sy + sh * 0.4699f);
    const float bx = std::floor(sx + sw * 0.2538f);
    auto next = [&]() { const ImVec2 at(bx, by); by += bsize.y + gap; return at; };

    // Back from a screen, the focus returns to the button that opened it.
    const bool from_online = f.came_from == Screen::Online || f.came_from == Screen::Create || f.came_from == Screen::Room;
    const bool from_options = f.came_from == Screen::Options;
    const bool solo = plate_button("##solo", T("Jugar solo", "Play alone"), next(), bsize, font_size, !updating);
    focus_on_enter(f, !from_online && !from_options);
    if (solo) {
        if (!check_rom(f.rom).empty()) { f.screen = Screen::Setup; return; }
        f.start_game = true;
    }
    const bool online = plate_button("##online", T("Jugar online", "Play online"), next(), bsize, font_size, !updating);
    focus_on_enter(f, from_online);
    if (online) {
        if (!check_rom(f.rom).empty()) { f.screen = Screen::Setup; return; }
        f.message.clear();
        f.screen = Screen::Online;
    }
    const bool options = plate_button("##options", T("Opciones", "Options"), next(), bsize, font_size, true);
    focus_on_enter(f, from_options);
    if (options) {
        f.message.clear();
        f.screen = Screen::Options;
    }
    if (plate_button("##quit", T("Salir", "Quit"), next(), bsize, font_size, true)) f.quit = true;

    if (!f.message.empty()) {  // a note (ROM verified, ...) on a dark plate under the buttons
        ImFont* font = ImGui::GetFont();
        const float fs = std::max(14.0f, sw * 0.03f);
        const ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, sw * 0.8f, f.message.c_str());
        const ImVec2 at(std::floor(sx + (sw - ts.x) / 2), std::floor(by + gap * 4));
        dl->AddRectFilled(ImVec2(at.x - 12, at.y - 6), ImVec2(at.x + ts.x + 12, at.y + ts.y + 6), hex(0x241942, 235));
        dl->AddRect(ImVec2(at.x - 12, at.y - 6), ImVec2(at.x + ts.x + 12, at.y + ts.y + 6), hex(0xffe36d), 0, 0, 2);
        dl->AddText(font, fs, at, f.message_bad ? hex(0xff8a9a) : hex(0xfff9df), f.message.c_str(), nullptr, sw * 0.8f);
    }

    // Version tag, bottom left of the window: cream on a plum plate.
    const std::string version = std::string("KAM'O ") + KAMO_VERSION;
    ImFont* vfont = g_big_font ? g_big_font : ImGui::GetFont();
    const float vs = std::clamp(H * 0.03f, 15.0f, 24.0f);
    const ImVec2 vsz = vfont->CalcTextSizeA(vs, FLT_MAX, 0, version.c_str());
    const ImVec2 vat(std::floor(wp.x + W * 0.02f + 8), std::floor(wp.y + H - H * 0.021f - vsz.y - 4));
    dl->AddRectFilled(ImVec2(vat.x - 8, vat.y - 4), ImVec2(vat.x + vsz.x + 8, vat.y + vsz.y + 4), hex(0x352050, 235), 5);
    dl->AddText(vfont, vs, ImVec2(vat.x + 2, vat.y + 2), hex(0x150c26), version.c_str());
    dl->AddText(vfont, vs, vat, hex(0xfff9df), version.c_str());
    draw_update_bar(f);
}

// Behind every other screen: the menu's sky, side strips and lower scene, a few twinkling pixel
// stars where the title art would be, and a dark veil so panels and text stay readable.
void draw_backdrop(Front& f) {
    if (!menu_art_ready(f)) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 wp = ImGui::GetWindowPos();
    const float W = ImGui::GetWindowWidth(), H = ImGui::GetWindowHeight();
    sky_gradient(dl, wp, ImVec2(wp.x + W, wp.y + H));
    const float sw = std::floor(std::min(W, H * kStageW / kStageH)), sh = std::floor(sw * kStageH / kStageW);
    const float sx = std::floor(wp.x + (W - sw) / 2), sy = std::floor(wp.y + (H - sh) / 2);
    if (sx > wp.x + 1) {
        if (f.art.wing_left.id)
            dl->AddImage(static_cast<ImTextureID>(f.art.wing_left.id), wp, ImVec2(sx, wp.y + H));
        if (f.art.wing_right.id)
            dl->AddImage(static_cast<ImTextureID>(f.art.wing_right.id), ImVec2(sx + sw, wp.y), ImVec2(wp.x + W, wp.y + H));
    }
    dl->AddImage(static_cast<ImTextureID>(f.art.scene.id), ImVec2(sx, std::floor(sy + sh * 0.46015f)), ImVec2(sx + sw, sy + sh));
    static const float stars[][3] = {{0.08f, 0.10f, 3}, {0.22f, 0.05f, 2}, {0.35f, 0.16f, 2}, {0.52f, 0.07f, 3},
                                     {0.66f, 0.13f, 2}, {0.81f, 0.06f, 3}, {0.93f, 0.17f, 2}, {0.15f, 0.27f, 2},
                                     {0.44f, 0.29f, 2}, {0.74f, 0.25f, 2}, {0.88f, 0.33f, 3}, {0.04f, 0.38f, 2}};
    const Uint32 now = SDL_GetTicks();
    for (int i = 0; i < int(std::size(stars)); ++i) {
        if ((now / 220 + unsigned(i) * 5) % 13 == 0) continue;  // a slow twinkle
        const float px = stars[i][2];
        const ImVec2 c(std::floor(wp.x + W * stars[i][0]), std::floor(wp.y + H * stars[i][1]));
        const ImU32 col = (now / 220 + unsigned(i)) % 9 == 0 ? hex(0xfff29b) : hex(0xffffff, 220);
        dl->AddRectFilled(ImVec2(c.x - px / 2, c.y - px * 1.5f), ImVec2(c.x + px / 2, c.y + px * 1.5f), col);
        dl->AddRectFilled(ImVec2(c.x - px * 1.5f, c.y - px / 2), ImVec2(c.x + px * 1.5f, c.y + px / 2), col);
    }
    dl->AddRectFilled(wp, ImVec2(wp.x + W, wp.y + H), hex(0x120c26, 120));
}

// The previous menu, kept for a copy without the pixel art.
void screen_menu_plain(Front& f) {
    ImGui::Dummy(ImVec2(0, 24));
    draw_logo(f, 400);
    ImGui::Dummy(ImVec2(0, 28));
    // While an update downloads and installs, the game waits: it would be replaced under it.
    const bool updating = f.updater.busy() && !f.install_failed;
    if (big_button(T("Jugar solo", "Play alone"), 340, !updating)) {
        if (!check_rom(f.rom).empty()) { f.screen = Screen::Setup; return; }
        f.start_game = true;
    }
    if (big_button(T("Jugar online", "Play online"), 340, !updating)) {
        if (!check_rom(f.rom).empty()) { f.screen = Screen::Setup; return; }
        f.message.clear();
        f.screen = Screen::Online;
    }
    if (big_button(T("Opciones", "Options"))) { f.message.clear(); f.screen = Screen::Options; }
    if (big_button(T("Salir", "Quit"))) f.quit = true;
    draw_message(f);
    ImGui::SetCursorPos(ImVec2(28, ImGui::GetWindowHeight() - 40));
    ImGui::TextDisabled("KAMO %s", KAMO_VERSION);
    draw_update_bar(f);
}

bool g_lobby_opened = false;

bool ensure_lobby(Front& f) {
    if (f.np) return true;
    try {
        RecompLauncherCGameInfo gi{};
        gbarecomp_seam::configure_netplay(gi, *f.options, f.dir.string());
        f.np = recomp_netplay_host_callbacks();
        g_lobby_opened = f.np != nullptr;
        // Online rooms work like LAN rooms: everyone, the host too, presses "I'm ready".
        rnet_lobby_set_manual_ready(1);
        g_online_log = f.dir / "netplay" / "online.log";
        online_log("---- KAMO %s online, lobby %s", KAMO_VERSION,
                   f.np && f.np->default_url ? f.np->default_url(f.np->ctx) : "?");
        f.lobby_version = f.options->netplay->build_identity.substr(0, 31);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "KAMO: online unavailable: %s\n", e.what());
        note(f, T("El modo online no está disponible en esta copia.", "Online play is not available in this copy."), true);
        f.screen = Screen::Menu;
        return false;
    }
    return f.np != nullptr;
}

// What a lobby error code means for the player, and what to do about it.
std::string explain_lobby_error(const char* e) {
    auto is = [e](const char* code) { return std::strcmp(e, code) == 0; };
    if (is("bad_password") || is("wrong_password")) return T("Contraseña incorrecta.", "Wrong password.");
    if (is("lobby_full") || is("full")) return T("La sala está llena.", "The room is full.");
    if (is("ice_not_connected") || is("host_relay_unproven"))
        return T("Un jugador no pudo conectarse con el anfitrión. Espera a que la línea Conexión diga que "
                 "todos están conectados y pulsa Empezar partida otra vez. Si alguien no conecta nunca, "
                 "prueba con otro anfitrión.",
                 "A player could not connect to the host. Wait until the Connection line says everyone is "
                 "connected, then press Start match again. If someone never connects, try another host.");
    if (is("missing_endpoints"))
        return T("El servidor no envió las direcciones de la partida. Pulsa Empezar partida otra vez.",
                 "The server sent no match addresses. Press Start match again.");
    if (is("not_ready") || is("not_all_ready"))
        return T("Todos tienen que estar listos.", "Everyone must be ready.");
    if (is("version_mismatch") || is("game_version"))
        return T("Alguien tiene otra versión de KAMO. Todos deben usar la misma.",
                 "Someone has another KAMO version. Everyone needs the same one.");
    // LAN / Direct IP rooms
    if (is("host_left")) return T("El anfitrión cerró la sala.", "The host closed the room.");
    if (is("kicked")) return T("El anfitrión te sacó de la sala.", "The host removed you from the room.");
    if (is("lan_room_timeout"))
        return T("Sin respuesta durante 10 segundos. Comprueba la dirección y el puerto del anfitrión, que la "
                 "sala siga abierta y que el Firewall de Windows del anfitrión deje pasar a KAMO.",
                 "No answer for 10 seconds. Check the host's address and port, that the room is still open, "
                 "and that Windows Firewall on the host lets KAMO in.");
    if (is("lan_room_failed"))
        return T("La sala LAN no respondió como se esperaba: puede que ya haya empezado o cerrado, o que la "
                 "dirección no sea correcta.",
                 "The LAN room did not answer as expected: it may have started or closed, or the address "
                 "is wrong.");
    if (is("peer_not_ready"))
        return T("Un jugador no confirmó a tiempo. Pulsa Empezar partida otra vez.",
                 "A player did not confirm in time. Press Start match again.");
    return std::string(T("El servidor respondió: ", "The server answered: ")) + e;
}

// Shows the backend's pending error, if any, and returns its code ("" when none).
std::string lobby_error(Front& f) {
    if (!f.np->last_error) return {};
    const char* e = f.np->last_error(f.np->ctx);
    if (!e || !e[0]) return {};
    const std::string code = e;  // the clear below empties e
    online_log("lobby error: %s", e);
    note(f, explain_lobby_error(e) + "\n" + T("(código: ", "(code: ") + e +
                T(" · detalles en ", " · details in ") + KAMO_ONLINE_LOG + ")", true);
    if (f.np->clear_last_error) f.np->clear_last_error(f.np->ctx);
    return code;
}

// The lobby server only seats players signed in with Discord (once per PC; the key is kept
// in netplay_secret next to KAMO.exe). Returns true when signed in.
bool sign_in_card(Front& f) {
    const auto* np = f.np;
    if (!np->account_state) return true;
    const int state = np->account_state(np->ctx);
    if (state == RECOMP_LAUNCHER_ACCOUNT_SIGNED_IN) return true;
    ImGui::Dummy(ImVec2(0, 30));
    centered_text(T("Para jugar online, inicia sesión con Discord. Solo hace falta la primera vez.",
                    "To play online, sign in with Discord. You only need to do this once."));
    ImGui::Dummy(ImVec2(0, 16));
    if (state == RECOMP_LAUNCHER_ACCOUNT_WAITING) {
        centered_text(T("Termina el inicio de sesión en tu navegador...",
                        "Finish signing in in your browser..."), kSoftInk);
    } else {
        if (big_button(T("Iniciar sesión con Discord", "Sign in with Discord"), 400)) {
            if (np->account_login_begin(np->ctx) != 0) {
                const char* e = np->account_error ? np->account_error(np->ctx) : "";
                note(f, std::string(T("No se pudo iniciar sesión. ", "Could not sign in. ")) + (e ? e : ""), true);
            } else {
                f.message.clear();
            }
        }
        if (state == RECOMP_LAUNCHER_ACCOUNT_FAILED && np->account_error) {
            const char* e = np->account_error(np->ctx);
            if (e && e[0]) { ImGui::Spacing(); centered_text(e, kBad); }
        }
    }
    // LAN / Direct IP rooms need no sign-in; players missed the small switch in the corner and
    // thought a LAN room needed Discord too.
    ImGui::Dummy(ImVec2(0, 28));
    centered_text(T("Las salas LAN / IP directa (misma red, Radmin VPN...) no necesitan Discord.",
                    "LAN / Direct IP rooms (same network, Radmin VPN...) need no Discord."), kSoftInk);
    ImGui::Dummy(ImVec2(0, 8));
    if (big_button(T("Jugar en LAN / IP directa", "Play on LAN / Direct IP"), 400)) {
        f.lan = true;
        f.settings.lan = true;
        save_settings(f.dir, f.settings);
        f.message.clear();
        f.next_list = 0;
    }
    draw_message(f);
    ImGui::SetCursorPos(ImVec2(28, ImGui::GetWindowHeight() - 62));
    if (back_button(T("Volver", "Back"), 140) || back_pressed()) { f.message.clear(); f.screen = Screen::Menu; }
    return false;
}

// Developer switch: KAMO_LAN_TEST=1 opens Play online on LAN / Direct IP rooms and gives this
// window its own name (LAN-<n>, never saved), to try the room flow with several windows on one PC.
bool lan_test() {
    static const bool on = [] { const char* e = SDL_getenv("KAMO_LAN_TEST"); return e && e[0] == '1'; }();
    return on;
}

// ---- LAN / Direct IP rooms ------------------------------------------------------------------
// recomp-ui's 2-4 seat LAN room over recomp-net (patches recomp-net-0002-lan-room.patch and
// gbarecomp-0008-lan-room-seats.patch): no lobby server and no sign-in. The host's UDP port
// (7777 or the next free one) carries the room and then the match. Other PCs on the network
// hear the room by UDP broadcast; anyone can also join by typing the host's address.
bool is_lan_row(const char* lobby_id) {
    return std::strncmp(lobby_id, "lr4:", 4) == 0 || std::strncmp(lobby_id, "lan:", 4) == 0;
}

// This PC's IPv4 addresses: the default route's first, loopback last (recomp-net's order).
std::vector<std::string> local_addresses(const Front& f) {
    std::vector<std::string> out;
    for (int i = 0; f.np->local_address_get; ++i) {
        RecompLauncherCNetplayLocalAddress a{};
        if (!f.np->local_address_get(f.np->ctx, i, &a) || !a.address[0]) break;
        out.push_back(a.address);
    }
    return out;
}

// The address a LAN room is announced with: the first private one (a VPN can own the default
// route), else the first one, else loopback (then only this PC can join).
std::string lan_address(const std::vector<std::string>& addresses) {
    for (const auto& a : addresses)
        if (is_private_ipv4(a)) return a;
    return addresses.empty() ? "127.0.0.1" : addresses[0];
}

// The errors that end a LAN room: it keeps reporting them, so the player goes back to the list.
bool lan_room_over(const std::string& code) {
    for (const char* over : {"host_left", "kicked", "lan_room_timeout", "lan_room_failed", "bad_password",
                             "lobby_full", "version_mismatch"})
        if (code == over) return true;
    return false;
}

// Bottom right of Play online: Internet rooms or LAN / Direct IP rooms. Play online opens on the
// last choice (kamo.ini `lan`).
void mode_switch(Front& f) {
    const char* label = f.lan ? T("Salas por internet", "Internet rooms") : T("LAN / IP directa", "LAN / Direct IP");
    const float w = g_plate ? back_plate_width(label)
                            : ImGui::CalcTextSize(label).x + ImGui::GetStyle().FramePadding.x * 2;
    ImGui::SetCursorPos(ImVec2(ImGui::GetWindowWidth() - 28 - w, ImGui::GetWindowHeight() - 62));
    if (!back_button(label, w)) return;
    f.lan = !f.lan;
    f.settings.lan = f.lan;
    save_settings(f.dir, f.settings);
    f.message.clear();
    f.next_list = 0;
}

// Right before a LAN room is created or joined. The room reads the player's name from the backend
// then (signed in, the backend's pump puts the Discord handle back afterwards), and an error an
// earlier LAN room left pending must not end the new one.
void prepare_lan_room(Front& f) {
    if (!f.lan) return;
    if (f.np->clear_last_error) f.np->clear_last_error(f.np->ctx);
    if (f.name[0]) f.np->set_player_name(f.np->ctx, f.name);
}

// A room joined from the list: its title and, for a LAN room, the host's address.
void joined_row(Front& f, const RecompLauncherCNetplayLobby& row) {
    f.room_title = row.name;
    f.lan_ready = false;
    if (!is_lan_row(row.lobby_id)) return;
    f.lan_endpoint = row.lobby_id + 4;
    f.message.clear();
    online_log("LAN room: joining the host at %s", short_endpoint(f.lan_endpoint).c_str());
}

// Join by address: "ip[:port]", port 7777 when none is given.
void join_by_address(Front& f) {
    std::string address = f.lan_host;
    address.erase(0, address.find_first_not_of(" \t"));
    address.erase(address.find_last_not_of(" \t") + 1);
    if (address.empty()) return;
    if (address.find(':') == std::string::npos) address += ":7777";
    char bind[64];
    std::snprintf(bind, sizeof(bind), "0.0.0.0:%d", free_udp_port(7778));
    f.lan_ready = false;
    prepare_lan_room(f);
    if (f.np->join(f.np->ctx, ("lr4:" + address).c_str(), f.lan_password, bind) != 0) {
        note(f, T("No se pudo entrar en la sala.", "Could not join the room."), true);
        return;
    }
    f.room_title = f.lan_endpoint = address;  // the room's name replaces it once the room is heard
    f.lan_password[0] = '\0';  // a later room by address may have none
    f.message.clear();
    std::snprintf(f.lan_host, sizeof(f.lan_host), "%s", address.c_str());
    f.settings.lan_host = address;
    save_settings(f.dir, f.settings);
    online_log("LAN room: joining the host at %s", short_endpoint(address).c_str());
}

// The Connection line of a LAN room. The host: the address to share, the PC's other addresses
// (VPN, a second network) and the port to forward; a guest: the host it reached.
std::string lan_connection_status(const Front& f, bool host) {
    if (!host) return std::string(T("conectado al anfitrión en ", "connected to the host at ")) + f.lan_endpoint + ".";
    const auto colon = f.lan_endpoint.rfind(':');
    const std::string ip = f.lan_endpoint.substr(0, colon);
    const std::string port = colon == std::string::npos ? "?" : f.lan_endpoint.substr(colon + 1);
    std::string others;
    for (const auto& a : f.lan_addresses)
        if (a != ip && a != "127.0.0.1") others += (others.empty() ? "" : ", ") + a;
    std::string s = is_private_ipv4(ip)
                        ? T("los demás entran desde la lista LAN o con tu dirección ",
                            "others join from the LAN list or with your address ")
                        : T("esta sala no se anuncia en la red local (no hay dirección privada); los demás entran "
                            "con tu dirección ",
                            "this room is not announced on the LAN (no private address); others join with your "
                            "address ");
    s += f.lan_endpoint;
    if (!others.empty())
        s += std::string(T(" (otras direcciones de este PC: ", " (this PC's other addresses: ")) + others + ")";
    s += T(". El Firewall de Windows debe dejar entrar a KAMO; para jugadores fuera de tu red, redirige además "
           "el puerto UDP ",
           ". Windows Firewall must let KAMO in; for players outside your network, also forward UDP port ");
    s += port;
    s += T(" a este PC en tu router.", " to this PC on your router.");
    return s;
}

void screen_online(Front& f) {
    if (!ensure_lobby(f)) return;
    const auto* np = f.np;
    heading(f.lan ? T("Jugar en LAN", "Play on LAN") : T("Jugar online", "Play online"));
    // Signing in is for the lobby server only.
    if (!f.lan && !sign_in_card(f)) {
        mode_switch(f);
        return;
    }
    const bool signed_in = np->account_state && np->account_state(np->ctx) == RECOMP_LAUNCHER_ACCOUNT_SIGNED_IN;
    if (lan_test()) {
        if (!f.name[0]) std::snprintf(f.name, sizeof(f.name), "LAN-%u", unsigned(SDL_GetTicks() % 1000));
    } else if (np->account_handle) {
        const char* handle = np->account_handle(np->ctx);
        if (handle && handle[0]) std::snprintf(f.name, sizeof(f.name), "%s", handle);
    }
    const bool online = f.lan || np->connected(np->ctx);
    if (!online && !(np->connecting && np->connecting(np->ctx)) && SDL_GetTicks() >= f.next_list) {
        np->connect(np->ctx);
        f.next_list = SDL_GetTicks() + 3000;
    }
    if (np->in_lobby(np->ctx)) { f.screen = Screen::Room; return; }
    if (!f.lan && online && SDL_GetTicks() >= f.next_list) {
        np->request_list(np->ctx);
        f.next_list = SDL_GetTicks() + 2000;
    }
    lobby_error(f);

    ImGui::AlignTextToFramePadding();
    if (f.lan && !signed_in && !lan_test()) {  // no account on LAN: the name is typed here (kamo.ini)
        ImGui::TextUnformatted(T("Jugando como", "Playing as"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(260);
        if (text_field("##name", T("Tu nombre", "Your name"), f.name, sizeof(f.name))) {
            f.settings.name = f.name;
            save_settings(f.dir, f.settings);
        }
    } else {
        ImGui::Text("%s %s", T("Jugando como", "Playing as"), f.name);
        ImGui::SameLine();
        if ((!f.lan || signed_in) && np->account_sign_out && soft_button(T("Cerrar sesión", "Sign out"))) {
            np->account_sign_out(np->ctx);
            return;
        }
    }
    const bool named = f.name[0] != '\0';
    bool create_pressed;
    if (g_plate) {  // the menu's plate, right-aligned on the same row
        ImGui::SameLine(ImGui::GetWindowWidth() - 268);
        const ImVec2 size(240, std::floor(240.0f * 131 / 586));
        create_pressed = plate_button("##create", T("Crear una sala", "Create a room"),
                                      ImVec2(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y - 8), size,
                                      size.y * 0.42f, named && online);
    } else {
        ImGui::SameLine(ImGui::GetWindowWidth() - 228);
        create_pressed = button(T("Crear una sala", "Create a room"), 200, named && online);
    }
    if (create_pressed) {
        std::snprintf(f.room_name, sizeof(f.room_name), "%s %s", T("Sala de", "Room of"), f.name);
        f.message.clear();
        f.screen = Screen::Create;
    }
    ImGui::Spacing();

    // LAN mode: a row under the list to join by address, and room for the longer notes.
    float below = 0;
    if (f.lan) {
        below = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
        if (!f.message.empty())
            below += ImGui::CalcTextSize(f.message.c_str(), nullptr, false, 620).y + ImGui::GetStyle().ItemSpacing.y;
    }
    ImGui::BeginChild("rooms", ImVec2(0, ImGui::GetContentRegionAvail().y - 70 - below));
    if (!online) {
        ImGui::Dummy(ImVec2(0, 60));
        centered_text(T("Conectando con el servidor...", "Connecting to the server..."), kSoftInk);
    } else {
        int shown = 0;
        if (ImGui::BeginTable("list", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_PadOuterX)) {
            ImGui::TableSetupColumn(T("Sala", "Room"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(T("Jugadores", "Players"), ImGuiTableColumnFlags_WidthFixed, 110);
            ImGui::TableSetupColumn("Ping", ImGuiTableColumnFlags_WidthFixed, 90);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 150);
            ImGui::TableHeadersRow();
            for (int i = 0; i < np->list_count(np->ctx); ++i) {
                RecompLauncherCNetplayLobby row{};
                if (!np->list_get(np->ctx, i, &row)) continue;
                if (f.options->netplay && row.game_name != f.options->netplay->program_id) continue;
                if (is_lan_row(row.lobby_id) != f.lan) continue;  // each kind of room in its own list
                const bool same_version = f.lobby_version == row.game_version;
                ++shown;
                // By room, not by position: the list refreshes while the password popup is open.
                ImGui::PushID(row.lobby_id);
                ImGui::TableNextRow(0, 44);
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                ImGui::Text("%s%s", row.name, row.has_password ? T("  (privada)", "  (private)") : "");
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                ImGui::Text("%d / %d", row.player_count, row.max_slots);
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                if (row.latency_ms >= 0) ImGui::Text("%d ms", row.latency_ms);
                else ImGui::TextDisabled("-");
                ImGui::TableNextColumn();
                if (!same_version) {
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextDisabled("%s", T("otra versión", "other version"));
                } else if (button(T("Unirme", "Join"), 130, named && row.player_count < row.max_slots)) {
                    f.joining_id = row.lobby_id;
                    f.join_password[0] = '\0';
                    if (row.has_password) ImGui::OpenPopup("password");
                    else {
                        char bind[64];
                        std::snprintf(bind, sizeof(bind), "0.0.0.0:%d", free_udp_port(7778));
                        prepare_lan_room(f);
                        if (np->join(np->ctx, row.lobby_id, "", bind) != 0)
                            note(f, T("No se pudo entrar en la sala.", "Could not join the room."), true);
                        else joined_row(f, row);
                    }
                }
                if (ImGui::BeginPopupModal("password", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                    ImGui::TextUnformatted(T("Esta sala es privada. Escribe la contraseña:",
                                             "This room is private. Type its password:"));
                    ImGui::SetNextItemWidth(320);
                    text_field("##pw", nullptr, f.join_password, sizeof(f.join_password), ImGuiInputTextFlags_Password,
                               T("Contraseña de la sala", "Room password"));
                    if (button(T("Entrar", "Join"), 150)) {
                        char bind[64];
                        std::snprintf(bind, sizeof(bind), "0.0.0.0:%d", free_udp_port(7778));
                        prepare_lan_room(f);
                        if (np->join(np->ctx, f.joining_id.c_str(), f.join_password, bind) != 0)
                            note(f, T("No se pudo entrar en la sala.", "Could not join the room."), true);
                        else joined_row(f, row);
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::SameLine();
                    if (soft_button(T("Cancelar", "Cancel"), 150)) ImGui::CloseCurrentPopup();
                    ImGui::EndPopup();
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (!shown) {
            ImGui::Dummy(ImVec2(0, 40));
            if (f.lan)
                centered_text(T("No hay salas en tu red ahora mismo. Crea una, o entra en la de un amigo con su "
                                "dirección aquí abajo. (Si sabes que hay una, revisa el Firewall de Windows.)",
                                "No rooms on your network right now. Create one, or join a friend's room by its "
                                "address below. (If you know one is open, check Windows Firewall.)"), kSoftInk);
            else
                centered_text(T("No hay salas abiertas ahora mismo. ¡Crea una e invita a tus amigos!",
                                "No rooms are open right now. Create one and invite your friends!"), kSoftInk);
        }
    }
    ImGui::EndChild();
    panel_border();
    if (f.lan) {  // a room the broadcast does not reach: another network, a VPN, over the internet
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(T("Entrar por dirección:", "Join by address:"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(210);
        text_field("##address", "192.168.1.20:7777", f.lan_host, sizeof(f.lan_host), 0,
                   T("Dirección de la sala (IP:puerto)", "Room address (IP:port)"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(170);
        text_field("##lanpw", T("Contraseña, si tiene", "Password, if any"), f.lan_password,
                                 sizeof(f.lan_password), ImGuiInputTextFlags_Password);
        ImGui::SameLine();
        if (button(T("Unirme", "Join"), 130, named && f.lan_host[0])) join_by_address(f);
    }
    draw_message(f);
    ImGui::SetCursorPos(ImVec2(28, ImGui::GetWindowHeight() - 62));
    if (back_button(T("Volver", "Back"), 140) || back_pressed()) { f.message.clear(); f.screen = Screen::Menu; }
    mode_switch(f);
}

void screen_create(Front& f) {
    const auto* np = f.np;
    heading(f.lan ? T("Crear una sala LAN", "Create a LAN room") : T("Crear una sala", "Create a room"));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + center_x(560));
    ImGui::BeginChild("form", ImVec2(560, 0), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::TextUnformatted(T("Nombre de la sala", "Room name"));
    ImGui::SetNextItemWidth(-1);
    text_field("##room", nullptr, f.room_name, sizeof(f.room_name), 0, T("Nombre de la sala", "Room name"));
    ImGui::Spacing();
    ImGui::TextUnformatted(T("Jugadores", "Players"));
    // A LAN room offers the seats of the backend's LAN room.
    const int seats = f.lan && np->create_max_slots ? std::clamp(np->create_max_slots(np->ctx, 1), 2, 4) : 4;
    f.room_players = std::min(f.room_players, seats);
    for (int n = 2; n <= seats; ++n) {
        if (n > 2) ImGui::SameLine();
        char label[8];
        std::snprintf(label, sizeof(label), "%d", n);
        ImGui::RadioButton(label, &f.room_players, n);
    }
    ImGui::Spacing();
    ImGui::Checkbox(T("Sala privada (con contraseña)", "Private room (with a password)"), &f.room_private);
    if (f.room_private) {
        ImGui::SetNextItemWidth(-1);
        text_field("##pw", T("Contraseña", "Password"), f.password, sizeof(f.password));
    } else {
        ImGui::TextDisabled("%s", T("Cualquiera podrá verla en la lista y entrar.", "Anyone can see it in the list and join."));
    }
    ImGui::EndChild();
    panel_border();
    ImGui::Spacing();
    const bool ok = f.room_name[0] && (!f.room_private || f.password[0]);
    if (big_button(T("Crear", "Create"), 340, ok)) {
        // A LAN room is announced with one of this PC's addresses (lan_address).
        if (f.lan) f.lan_addresses = local_addresses(f);
        char endpoint[64];
        std::snprintf(endpoint, sizeof(endpoint), "%s:%d", f.lan ? lan_address(f.lan_addresses).c_str() : "0.0.0.0",
                      free_udp_port(7777));
        RecompLauncherCSettings settings{};
        prepare_lan_room(f);
        if (np->create(np->ctx, f.room_name, endpoint, f.room_private ? f.password : "", &settings,
                       f.lan ? 1 : 0, f.room_players) != 0) {
            // A LAN room that could not open leaves its error pending; the list would show it later.
            if (f.lan && np->clear_last_error) np->clear_last_error(np->ctx);
            note(f, T("No se pudo crear la sala. Inténtalo otra vez.", "Could not create the room. Try again."), true);
        } else {
            f.room_title = f.room_name;
            f.create_sent = true;
            f.lan_ready = false;
            if (f.lan) {
                f.lan_endpoint = endpoint;
                online_log("LAN room: hosting at %s for %d players", short_endpoint(endpoint).c_str(), f.room_players);
            }
            f.message.clear();
            f.screen = Screen::Room;
        }
    }
    draw_message(f);
    ImGui::SetCursorPos(ImVec2(28, ImGui::GetWindowHeight() - 62));
    if (back_button(T("Volver", "Back"), 140) || back_pressed()) { f.message.clear(); f.screen = Screen::Online; }
}

// ---- room: host crown and chat ----------------------------------------------------------
// A small pixel crown, drawn here (no game art), marks the room's host.
constexpr int kCrownW = 9, kCrownH = 7;
const char* const kCrown[kCrownH] = {
    "y...y...y",
    "yy.yyy.yy",
    "yyyyyyyyy",
    "yryybyyry",
    "yyyyyyyyy",
    "ooooooooo",
    ".........",
};

// Draws the crown at the cursor and moves past it, centred on a line of `line_h` pixels.
void crown(float px = 2, float line_h = 0) {
    if (line_h <= 0) line_h = ImGui::GetFrameHeight();
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float w = kCrownW * px, h = (kCrownH - 1) * px;
    const float top = std::floor(at.y + (line_h - h) * 0.5f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (int y = 0; y < kCrownH; ++y)
        for (int x = 0; x < kCrownW; ++x) {
            ImU32 c = 0;
            switch (kCrown[y][x]) {
            case 'y': c = IM_COL32(255, 196, 40, 255); break;
            case 'o': c = IM_COL32(214, 132, 16, 255); break;
            case 'r': c = IM_COL32(226, 40, 72, 255); break;
            case 'b': c = IM_COL32(70, 150, 255, 255); break;
            default: continue;
            }
            const ImVec2 a(std::floor(at.x + x * px), top + y * px);
            dl->AddRectFilled(a, ImVec2(a.x + px, a.y + px), c);
        }
    // A glint that comes and goes on the middle point.
    if ((SDL_GetTicks() / 300) % 7 == 0)
        dl->AddRectFilled(ImVec2(std::floor(at.x + 4 * px), top - px), ImVec2(std::floor(at.x + 5 * px), top), IM_COL32(255, 255, 255, 255));
    ImGui::Dummy(ImVec2(w, line_h));
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", T("Anfitrión", "Host"));
}

// ---- Kirby colours --------------------------------------------------------------------------
// Each player's Kirby colour travels to the room as a tagged chat line (KAMO hides them). Every
// player sends theirs on entering and again whenever the player count changes, since a player
// who joins later starts with an empty chat ring. A LAN room's chat line is one UDP datagram
// that nobody re-sends, so there each colour line goes out twice more, 2 and 6 seconds later.
constexpr const char* kColorTag = "#kamo-color ";

struct ColorChoice { const char* es; const char* en; std::uint32_t rgb; };
const ColorChoice kColorChoices[] = {
    {"Original", "Original", kOriginalColor}, {"Azul", "Blue", 0x3A7BFF},   {"Morado", "Purple", 0x9B59FF},
    {"Cian", "Cyan", 0x22D3EE},              {"Lima", "Lime", 0x9BE22D},   {"Naranja", "Orange", 0xFF8A1E},
    {"Dorado", "Gold", 0xFFC83A},            {"Vino", "Wine", 0xA3133A},   {"Negro", "Black", 0x2A2A35},
    {"Blanco", "White", 0xF2F2F2},           {"Gris", "Grey", 0x8C8C9A},   {"Chicle", "Bubblegum", 0xFF5FA8},
};

void read_room_colors(Front& f) {
    const auto* np = f.np;
    if (!np->chat_count || !np->chat_get) return;
    const size_t tag = std::strlen(kColorTag);
    for (int i = 0, n = np->chat_count(np->ctx); i < n; ++i) {
        RecompLauncherCNetplayChatMessage m{};
        if (!np->chat_get(np->ctx, i, &m) || !m.from[0]) continue;
        if (std::strncmp(m.text, kColorTag, tag) == 0) f.kirby_colors[m.from] = parse_kirby_color(m.text + tag);
    }
}

// This player's colour: KAMO_KIRBY_COLOR when set, else Options > Your Kirby.
std::uint32_t my_kirby_color(const Front& f) {
    return parse_kirby_color(f.kirby_override.empty() ? f.settings.kirby_color : f.kirby_override);
}

void share_my_color(Front& f, int count, bool lan_room) {
    const auto* np = f.np;
    const std::uint32_t mine = my_kirby_color(f);
    if (!np->chat_send) return;
    const Uint32 now = SDL_GetTicks();
    if (count != f.color_sent_count || mine != f.color_sent) {
        f.color_repeats = lan_room && count >= 2 ? 2 : 0;
        f.color_repeat_at = now + 2000;
    } else if (f.color_repeats > 0 && now >= f.color_repeat_at) {
        --f.color_repeats;
        f.color_repeat_at = now + 4000;
    } else {
        return;
    }
    f.color_sent_count = count;
    f.color_sent = mine;
    np->chat_send(np->ctx, (std::string(kColorTag) + kirby_color_text(mine)).c_str());
}

// A small colour swatch at the cursor, on a line of the frame height.
void color_swatch(std::uint32_t rgb, float side = 14) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float line = ImGui::GetFrameHeight();
    const ImVec2 a(std::floor(at.x), std::floor(at.y + (line - side) / 2));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, ImVec2(a.x + side, a.y + side), IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, 255), 3);
    dl->AddRect(a, ImVec2(a.x + side, a.y + side), IM_COL32(255, 249, 223, 160), 3, 0, 1);
    ImGui::Dummy(ImVec2(side, line));
}

// The puffball of the update bar, drawn in `rgb` (kOriginalColor keeps its pink): the preview
// of "Your Kirby" in Options.
void draw_puff_colored(ImDrawList* dl, ImVec2 at, float px, int frame, std::uint32_t rgb) {
    for (int y = 0; y < kPuffSize; ++y)
        for (int x = 0; x < kPuffSize; ++x) {
            const char k = kPuff[frame][y][x];
            ImU32 c = puff_color(k);
            if (!c) continue;
            if (rgb != kOriginalColor && (k == 'p' || k == 'l' || k == 'c' || k == 'r' || k == 'R')) {
                const float r = ((rgb >> 16) & 255) / 255.0f, g = ((rgb >> 8) & 255) / 255.0f, b = (rgb & 255) / 255.0f;
                const float shade = k == 'l' ? 1.35f : k == 'c' ? 0.8f : k == 'r' ? 0.62f : k == 'R' ? 0.45f : 1.0f;
                auto ch = [&](float v) { return int(std::clamp(v * shade + (k == 'l' ? 0.12f : 0.0f), 0.0f, 1.0f) * 255); };
                c = IM_COL32(ch(r), ch(g), ch(b), 255);
            }
            const ImVec2 a(std::floor(at.x + x * px), std::floor(at.y + y * px));
            dl->AddRectFilled(a, ImVec2(a.x + px, a.y + px), c);
        }
}

// The room's chat: every seated player sees every line. Lines come back from the server (or the
// LAN host), so a sent line appears once the room has it.
void draw_chat(Front& f, const std::string& host_name, float height) {
    const auto* np = f.np;
    ImGui::BeginChild("chat", ImVec2(0, height), ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::TextColored(kPinkActive, "%s", T("Chat de la sala", "Room chat"));
    const float input_h = ImGui::GetFrameHeight();
    ImGui::BeginChild("lines", ImVec2(0, ImGui::GetContentRegionAvail().y - input_h - ImGui::GetStyle().ItemSpacing.y));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6, 4));
    const int n = np->chat_count(np->ctx);
    std::uint32_t newest = 0;
    int shown = 0;
    for (int i = 0; i < n; ++i) {
        RecompLauncherCNetplayChatMessage m{};
        if (!np->chat_get(np->ctx, i, &m)) continue;
        newest = m.seq;
        if (std::strncmp(m.text, kColorTag, std::strlen(kColorTag)) == 0) continue;  // shared colours
        ++shown;
        ImGui::PushTextWrapPos(0);
        if (m.is_system || !m.from[0]) {
            ImGui::TextDisabled("%s", m.text);
        } else {
            const float line = ImGui::GetTextLineHeight();
            if (!host_name.empty() && host_name == m.from) { crown(2, line); ImGui::SameLine(0, 4); }
            ImGui::TextColored(m.is_local ? kPinkActive : kInk, "%s:", m.from);
            ImGui::SameLine(0, 6);
            ImGui::TextUnformatted(m.text);
        }
        ImGui::PopTextWrapPos();
    }
    if (!shown) ImGui::TextDisabled("%s", T("¡Saluda a tu equipo!", "Say hi to your team!"));
    if (newest != f.chat_seen) { ImGui::SetScrollHereY(1.0f); f.chat_seen = newest; }
    ImGui::PopStyleVar();
    ImGui::EndChild();

    const float send_w = 90;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - send_w - ImGui::GetStyle().ItemSpacing.x);
    bool send = text_field("##chat", T("Escribe un mensaje...", "Type a message..."), f.chat_line,
                                         sizeof(f.chat_line), ImGuiInputTextFlags_EnterReturnsTrue);
    if (send && !g_pad_input) ImGui::SetKeyboardFocusHere(-1);  // keep typing after Enter
    ImGui::SameLine();
    send |= button(T("Enviar", "Send"), send_w, f.chat_line[0] != 0);
    if (send && f.chat_line[0]) {
        if (np->chat_send(np->ctx, f.chat_line) == 0) f.chat_line[0] = '\0';
        else note(f, T("No se pudo enviar el mensaje.", "The message could not be sent."), true);
    }
    ImGui::EndChild();
    panel_border();
}

// One line on the room's connection, from recomp-net's host relay: in rooms of three or more
// the host carries the match, so its UDP port must be reachable by every guest. recomp-ui's own
// relay_status says nothing in rooms the server marks for ICE, which this build cannot run.
// Rooms of three or more on the lobby: true once the host's port is open and every guest has
// proven it reaches it. Without that the match cannot connect (the server starts it anyway and
// every window hangs on "Connecting"), so the host's Start waits for it.
bool host_relay_ready() {
    // Host relay over ICE (the default): every guest's link to the host is connected. No port is
    // opened on any PC; the waiting room connects one ICE link per guest.
    RNetHostIceStatus ice{};
    if (rnet_lobby_host_ice_status(&ice) && ice.role == 1)
        return ice.peer_count > 0 && ice.completed == ice.peer_count;
    RNetHostRelayStatus st{};
    if (!rnet_lobby_host_relay_status(&st) || st.role != 1) return false;
    if (!st.port.done || !st.port.endpoint[0]) return false;
    int guests = 0, proven = 0;
    for (int i = 0, n = rnet_lobby_member_count(); i < n; ++i) {
        RNetLobbyMember m{};
        if (!rnet_lobby_member_get(i, &m) || m.is_spectator || rnet_lobby_member_is_host(&m)) continue;
        ++guests;
        if (!std::strcmp(m.path, "direct") && m.path_fresh) ++proven;
    }
    return guests > 0 && proven == guests;
}

// The host's Start waits for this: over ICE (every room the lobby runs that way) every guest's
// link is connected, whatever the room's size; otherwise rooms of three or more wait until
// every guest reaches the host's UDP port (two-seat rooms take the server's route).
bool links_ready(int count) {
    RNetHostIceStatus ice{};
    if (rnet_lobby_host_ice_status(&ice) && ice.role == 1) return host_relay_ready();
    return count < 3 || host_relay_ready();
}

// KAMO_LOCAL_PEER=1 (developer switch, below): guests on this PC dial 127.0.0.1, so the host's
// public port is never proven; the start does not wait for it.
bool local_peer_test() {
    const char* lp = SDL_getenv("KAMO_LOCAL_PEER");
    return lp && lp[0] == '1';
}

std::string connection_status(Front& f, bool& problem) {
    RNetHostRelayStatus st{};
    char buf[320];
    problem = false;
    // Host relay over ICE: direct links, no port to open.
    RNetHostIceStatus ice{};
    if (rnet_lobby_host_ice_status(&ice) && ice.role == 1) {
        if (ice.peer_count == 0) return {};
        int failed = 0;
        for (int i = 0; i < ice.peer_count && i < RNET_HOST_ICE_MAX_PEERS; ++i)
            if (ice.peer[i].state == RNET_ICE_STATE_FAILED) ++failed;
        problem = failed > 0;
        if (ice.completed == ice.peer_count)
            std::snprintf(buf, sizeof(buf), T("lista, %d jugadores conectados.",
                                              "ready, %d players connected."), ice.peer_count);
        else
            std::snprintf(buf, sizeof(buf),
                          failed ? T("conectado con %d de %d jugadores; reintentando con los demás...",
                                     "connected to %d of %d players; retrying the others...")
                                 : T("conectando con los jugadores (%d de %d)...",
                                     "connecting to the players (%d of %d)..."),
                          ice.completed, ice.peer_count);
        return buf;
    }
    if (rnet_lobby_host_ice_status(&ice) && ice.role == 2) {
        if (ice.peer_count > 0 && ice.peer[0].state == RNET_ICE_STATE_COMPLETED)
            return T("lista.", "ready.");
        if (!std::strcmp(ice.last_report, "fail")) {
            problem = true;
            return T("no se pudo conectar con el anfitrión; reintentando... (algunas redes móviles o de "
                     "empresa no lo permiten)",
                     "could not connect to the host; retrying... (some mobile or office networks block it)");
        }
        return T("conectando con el anfitrión...", "connecting to the host...");
    }
    if (rnet_lobby_host_relay_status(&st) && st.role == 1) {
        int guests = 0, proven = 0;
        for (int i = 0, n = rnet_lobby_member_count(); i < n; ++i) {
            RNetLobbyMember m{};
            if (!rnet_lobby_member_get(i, &m) || m.is_spectator || rnet_lobby_member_is_host(&m)) continue;
            ++guests;
            if (!std::strcmp(m.path, "direct") && m.path_fresh) ++proven;
        }
        if (!st.port.done) {
            std::snprintf(buf, sizeof(buf), "%s", T("preparando...", "getting ready..."));
        } else if (!st.port.endpoint[0]) {
            problem = true;
            std::snprintf(buf, sizeof(buf),
                          T("no se pudo abrir tu puerto UDP %u (%s). Activa UPnP en tu router o abre ese puerto, "
                            "o los demás no podrán entrar a la partida.",
                            "your UDP port %u could not be opened (%s). Turn on UPnP on your router or forward "
                            "that port, or the others cannot join the match."),
                          unsigned(st.port.local_port), st.port.detail);
        } else {
            problem = guests > 0 && proven < guests;
            std::snprintf(buf, sizeof(buf),
                          T("%d de %d jugadores conectados.", "%d of %d players connected."), proven, guests);
        }
        return buf;
    }
    if (rnet_lobby_host_relay_status(&st) && st.role == 2) {
        if (!std::strcmp(st.last_report, "direct")) return T("lista.", "ready.");
        if (!std::strcmp(st.last_report, "fail")) {
            problem = true;
            return T("no llegas al anfitrión. El anfitrión debe activar UPnP o abrir su puerto UDP.",
                     "you cannot reach the host. The host must turn on UPnP or forward the UDP port.");
        }
        return T("comprobando si llegas al anfitrión...", "checking whether you reach the host...");
    }
    // Not a host-relay room (two seats go through the server): recomp-ui's text, if any.
    if (f.np->relay_status) {
        char status[256] = {};
        if (f.np->relay_status(f.np->ctx, status, sizeof(status)) && status[0]) return status;
    }
    return {};
}

void screen_room(Front& f) {
    const auto* np = f.np;
    const std::string error = lobby_error(f);
    const bool lan_room = recomp_netplay_host_in_lan() != 0;
    if (lan_room && lan_room_over(error)) {  // the note says why
        if (error == "lan_room_timeout" && np->is_host(np->ctx))  // a guest never confirmed the start
            note(f, T("Un jugador no respondió al empezar la partida y la sala se cerró. Créala otra vez.\n"
                      "(código: lan_room_timeout)",
                      "A player did not answer the start in time, so the room closed. Create it again.\n"
                      "(code: lan_room_timeout)"), true);
        leave_room(f);
        f.screen = Screen::Online;
        return;
    }
    if (!np->in_lobby(np->ctx)) {
        // Joining takes a moment; a room that closed sends the player back to the list.
        if (!f.waiting_since) f.waiting_since = SDL_GetTicks();
        if (SDL_GetTicks() - f.waiting_since > 8000) {
            f.waiting_since = 0;
            leave_room(f);
            note(f, T("Saliste de la sala.", "You left the room."), true);
            f.screen = Screen::Online;
            return;
        }
        heading(f.room_title.c_str());
        centered_text(T("Entrando...", "Joining..."), kSoftInk);
        return;
    }
    f.create_sent = false;
    f.waiting_since = 0;
    // A LAN room clears every ready flag when its roster or settings change (a join, the delay set
    // at Start); the launch gate announces "I'm ready" again after each change.
    if (lan_room && np->local_launch_gate_set) np->local_launch_gate_set(np->ctx, f.lan_ready ? 1 : 0);
    share_my_color(f, np->member_count(np->ctx), lan_room);
    read_room_colors(f);
    if (np->launch_pending(np->ctx)) {
        RecompLauncherCNetplayLaunch launch{};
        if (np->fill_launch(np->ctx, &launch) && launch.enabled) {
            try {
                // Over ICE this takes the waiting room's connected links, which must happen
                // before the launch is cleared.
                struct ClearLaunch {
                    const RecompLauncherCNetplayCallbacks* np;
                    ~ClearLaunch() { np->clear_launch_pending(np->ctx); }
                } clear_launch{np};
                gbarecomp_seam::accept_netplay(launch, *f.options);
                // Developer switch: KAMO_LOCAL_PEER=1 runs several windows of one PC as separate
                // players. Guests dial the host on 127.0.0.1 (the lobby hands out the public
                // address, which needs NAT hairpinning) from a port of their own (guests on one
                // PC would otherwise all pick the same free port when they joined). LAN rooms
                // need neither: guests dial the address they joined, from the port they joined from.
                if (const char* lp = SDL_getenv("KAMO_LOCAL_PEER"); !lan_room && lp && lp[0] == '1') {
                    auto& n = *f.options->netplay;
                    if (!n.peer_endpoint.empty() && n.local_seat != 0) {
                        n.peer_endpoint = "127.0.0.1" + n.peer_endpoint.substr(n.peer_endpoint.rfind(':'));
                        n.bind_endpoint = "0.0.0.0:" + std::to_string(free_udp_port(7790 + int(n.local_seat)));
                        online_log("dev KAMO_LOCAL_PEER: dialing the host on this PC");
                    }
                }
                f.options->netplay->log_line = [](const std::string& line) { online_log("%s", line.c_str()); };
                // Options > Online: once everyone has agreed the save, this player's own console save
                // goes to their single-player save (copy_online_save); the next menu says how it went.
                if (f.settings.copy_online_progress) {
                    const bool resumed = !f.options->netplay->resume_path.empty();
                    f.options->netplay->agreed_owner_save = [dir = f.dir, resumed](const std::filesystem::path& save,
                            const std::vector<std::uint8_t>& started, const std::vector<std::uint8_t>& agreed) {
                        std::string detail;
                        const OnlineCopy result = copy_online_save(save, started, agreed, resumed, detail);
                        online_log("single-player save %s: %s%s%s", utf8(save.filename()).c_str(),
                                   online_copy_name(result), detail.empty() ? "" : ", ", detail.c_str());
                        if (result != OnlineCopy::Unchanged)
                            std::ofstream(dir / "netplay" / "online-save.txt", std::ios::trunc) << online_copy_name(result) << "\n";
                    };
                } else {
                    f.options->netplay->agreed_owner_save = nullptr;
                }
                {   // Names and colours by cable port: lobby seat s plays cable port seat_machine[s].
                    KirbyLooks looks;
                    looks.show_names = f.settings.show_names;
                    looks.colors.fill(kOriginalColor);
                    auto& n = *f.options->netplay;
                    std::string summary;
                    for (int s = 0, members = np->member_count(np->ctx); s < members && s < int(n.player_count); ++s) {
                        RecompLauncherCNetplayMember m{};
                        if (!np->member_get(np->ctx, s, &m) || m.is_spectator) continue;
                        const unsigned port = n.seat_machine[s];
                        if (port >= unsigned(kKirbyPorts)) continue;
                        // A LAN room has closed its socket by now and marks no member as local.
                        const bool local = m.is_local || (lan_room && unsigned(s) == n.local_seat);
                        looks.names[port] = std::string(m.display_name).substr(0, 16);
                        if (local) looks.colors[port] = my_kirby_color(f);
                        else if (const auto it = f.kirby_colors.find(m.display_name); it != f.kirby_colors.end())
                            looks.colors[port] = it->second;
                        summary += " P" + std::to_string(port + 1) + "=" + m.display_name + "/" + kirby_color_text(looks.colors[port]);
                    }
                    install_kirby_looks(n, looks);
                    online_log("kirby looks:%s (names %s)", summary.c_str(), looks.show_names ? "on" : "off");
                }
                const auto& l = *f.options->netplay;
                // 3-4 seats ride the host relay: cap how far the delay controller may climb (it
                // reached 16 frames on a 55 ms link). Read once by the engine of this match.
                {
                    const int cap = l.player_count >= 3 ? std::max(kRelayDelayMax, int(l.input_delay)) : 16;
#if defined(_WIN32)
                    _putenv_s("RBE_RB_DELAY_MAX", std::to_string(cap).c_str());
#else
                    setenv("RBE_RB_DELAY_MAX", std::to_string(cap).c_str(), 1);
#endif
                    online_log("delay may adjust up to %d frames", cap);
                }
                online_log("launch: %u players, seat %u, route %s, bind %s, peer %s, delay %u, %s, filter %s%s",
                           l.player_count, l.local_seat, transport_name(gbarecomp::gba_netplay_transport(l)),
                           short_endpoint(l.bind_endpoint).c_str(), short_endpoint(l.peer_endpoint).c_str(),
                           l.input_delay, l.rollback ? "rollback" : "delay-sync", f.settings.filter.c_str(),
                           l.resume_path.empty() ? "" : ", resuming the saved match");
                online_log("graphics: %s (choice %s)", graphics_adapter_name().c_str(), f.settings.gpu.c_str());
                f.start_game = true;
                return;
            } catch (const std::exception& e) {
                online_log("launch refused by KAMO: %s", e.what());
                note(f, std::string(T("No se pudo empezar la partida: ", "The match could not start: ")) + e.what() +
                            T(" (detalles en ", " (details in ") + KAMO_ONLINE_LOG + ")", true);
                if (lan_room) {  // the room keeps handing out the same launch: leave it, keep the note
                    leave_room(f);
                    f.screen = Screen::Online;
                    return;
                }
            }
        }
    }

    const bool host = np->is_host(np->ctx) != 0;
    const int count = np->member_count(np->ctx);
    if (lan_room && !host && count == 0) {  // joined; the host has not answered yet (10 s at most)
        heading(f.room_title.c_str());
        centered_text((std::string(T("Contactando con el anfitrión en ", "Reaching the host at ")) + f.lan_endpoint +
                       "...").c_str(), kSoftInk);
        draw_message(f);
        ImGui::SetCursorPos(ImVec2(28, ImGui::GetWindowHeight() - 62));
        if (back_button(T("Cancelar", "Cancel"), 140)) {
            leave_room(f);
            f.message.clear();
            f.screen = Screen::Online;
        }
        return;
    }
    if (lan_room && !host && f.room_title == f.lan_endpoint) {  // joined by address: the name once heard
        for (int i = 0, n = np->list_count(np->ctx); i < n; ++i) {
            RecompLauncherCNetplayLobby row{};
            if (np->list_get(np->ctx, i, &row) && is_lan_row(row.lobby_id) && f.lan_endpoint == row.lobby_id + 4) {
                f.room_title = row.name;
                break;
            }
        }
    }
    const int max = np->lobby_max_slots ? np->lobby_max_slots(np->ctx) : 4;
    if (!f.logged_in_room) {
        f.logged_in_room = true;
        online_log("in room \"%s\" as %s, %d of %d seats", f.room_title.c_str(), host ? "host" : "guest", count, max);
    }
    if (count != f.logged_count) {
        f.logged_count = count;
        std::string names;
        for (int i = 0; i < count; ++i) {
            RecompLauncherCNetplayMember m{};
            if (!np->member_get(np->ctx, i, &m)) continue;
            names += std::string(i ? ", " : "") + m.display_name + (m.is_host ? " (host)" : "");
        }
        online_log("players %d/%d: %s", count, max, names.c_str());
    }
    heading(f.room_title.c_str());
    char sub[96];
    std::snprintf(sub, sizeof(sub), T("%d de %d jugadores", "%d of %d players"), count, max);
    centered_text(sub, kSoftInk);
    ImGui::Spacing();

    int slowest = -1;
    std::vector<int> rtts;
    std::string host_name;
    const bool has_chat = np->chat_send && np->chat_count && np->chat_get;
    // Players and chat grow with the window, leaving room for the lines and buttons below.
    const float panel_h = std::clamp(ImGui::GetContentRegionAvail().y - 260.0f, 250.0f, 520.0f);
    const float members_w = has_chat ? std::floor(ImGui::GetContentRegionAvail().x * 0.56f) : 0;
    ImGui::BeginChild("members", ImVec2(members_w, panel_h), ImGuiChildFlags_AlwaysUseWindowPadding);
    if (ImGui::BeginTable("m", 4, ImGuiTableFlags_RowBg)) {
        const float seat_w = ImGui::CalcTextSize((std::string(T("Jugador", "Player")) + " 4").c_str()).x + 2;
        const float state_w = ImGui::CalcTextSize(T("Esperando", "Waiting")).x + 2;
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, std::max(has_chat ? 96.0f : 110.0f, seat_w));
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, std::max(has_chat ? 96.0f : 120.0f, state_w));
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, has_chat ? 64 : 90);
        for (int i = 0; i < count; ++i) {
            RecompLauncherCNetplayMember m{};
            if (!np->member_get(np->ctx, i, &m)) continue;
            if (!m.is_local && m.latency_ms < kPingUnmeasured && m.latency_ms > slowest) slowest = m.latency_ms;
            if (!m.is_local) rtts.push_back(m.latency_ms);
            ImGui::TableNextRow(0, 40);
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(kPinkActive, "%s %d", T("Jugador", "Player"), i + 1);
            ImGui::TableNextColumn();
            if (m.is_host) {
                host_name = m.display_name;
                crown();
                ImGui::SameLine(0, 6);
            }
            {
                std::uint32_t color = kOriginalColor;
                if (m.is_local) color = my_kirby_color(f);
                else if (const auto it = f.kirby_colors.find(m.display_name); it != f.kirby_colors.end()) color = it->second;
                if (color != kOriginalColor) { color_swatch(color); ImGui::SameLine(0, 6); }
            }
            ImGui::AlignTextToFramePadding();
            ImGui::Text("%s%s", m.display_name, m.is_local ? T("  - tú", "  - you") : "");
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            if (m.ready) ImGui::TextColored(kGood, "%s", T("Listo", "Ready"));
            else ImGui::TextDisabled("%s", T("Esperando", "Waiting"));
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            if (!m.is_local && m.latency_ms >= 0 && m.latency_ms < kPingUnmeasured) ImGui::Text("%d ms", m.latency_ms);
            else if (!m.is_local) ImGui::TextDisabled("...");
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
    panel_border();
    if (has_chat) {
        ImGui::SameLine();
        draw_chat(f, host_name, panel_h);
    }

    // The route the match will take: whether the host's port is open and which guests reach it.
    // In a LAN room: the address to share (its addresses are logged once, shortened, at create/join).
    {
        bool problem = false;
        const std::string status = lan_room ? lan_connection_status(f, host) : connection_status(f, problem);
        if (!status.empty()) {
            if (!lan_room && f.relay_seen != status) { f.relay_seen = status; online_log("connection: %s", status.c_str()); }
            // A LAN host shares only its address here; how others reach it is in the tooltip.
            const std::string shown = lan_room && host
                ? std::string(T("Tu dirección: ", "Your address: ")) + f.lan_endpoint
                : std::string(T("Conexión: ", "Connection: ")) + status;
            ImGui::PushTextWrapPos(0);
            ImGui::PushStyleColor(ImGuiCol_Text, problem ? kBad : kSoftInk);
            ImGui::TextUnformatted(shown.c_str());
            ImGui::PopStyleColor();
            ImGui::PopTextWrapPos();
            if (lan_room && host) hint(status.c_str());
        }
    }
    ImGui::Spacing();

    // In a LAN room the launch gate above carries "I'm ready" (and keeps it across changes).
    const bool ready = lan_room ? f.lan_ready : np->local_ready(np->ctx) != 0;
    const float row = 260 * 2 + 12;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + center_x(row));
    if (button(ready ? T("Ya no estoy listo", "Not ready") : T("Estoy listo", "I'm ready"), 260)) {
        if (lan_room) f.lan_ready = !ready;
        else np->set_ready(np->ctx, ready ? 0 : 1);
    }
    ImGui::SameLine();
    if (host) {
        const bool relay_ok = lan_room || local_peer_test() || links_ready(count);
        const bool can_start = count >= 2 && np->all_ready(np->ctx) && relay_ok;
        if (button(T("Empezar partida", "Start match"), 260, can_start)) {
            const bool fixed = f.settings.input_delay > 0;
            const StartDelay sd = start_delay(rtts);
            const int delay = fixed ? f.settings.input_delay : sd.frames;
            set_engine_auto_delay(!fixed);
            if (np->input_delay_set) np->input_delay_set(np->ctx, delay);
            if (fixed) online_log("input delay %d, fixed in Options (auto-adjust off)", delay);
            else online_log("input delay starts at %d (slowest input path ~%d ms one way; auto-adjust on)",
                            delay, sd.path_ms);
            RecompLauncherCSettings settings{};
            online_log("start pressed: %d players, input delay %d (slowest ping %d ms)", count, delay, slowest);
            if (np->request_start(np->ctx, &settings) != 0) {
                online_log("start refused locally (not everyone ready?)");
                note(f, T("No se pudo empezar. ¿Están todos listos?", "Could not start. Is everyone ready?"), true);
            }
        }
    } else {
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", T("El anfitrión empieza la partida.", "The host starts the match."));
    }
    if (host && !(count >= 2 && np->all_ready(np->ctx)))
        centered_text(T("Empieza cuando todos estén listos.", "Starts once everyone is ready."), kSoftInk);
    else if (host && count >= 2 && !lan_room && !local_peer_test() && !links_ready(count))
        centered_text(T("Esperando a que todos se conecten...", "Waiting for everyone to connect..."), kSoftInk);
    draw_message(f);
    ImGui::SetCursorPos(ImVec2(28, ImGui::GetWindowHeight() - 62));
    if (back_button(T("Salir de la sala", "Leave room"), 200)) {
        leave_room(f);
        f.message.clear();
        f.screen = Screen::Online;
    }
}

// Image filters (Options > Display and sound), saved by id in kamo.ini. Smooth scales the picture
// to the window linearly. HQ2x-HQ4x first enlarge it 2-4 times with hqx (gbarecomp-hqx.dll), then
// scale it smoothly too: those sizes rarely fit the window exactly, and nearest scaling would
// give uneven pixel widths. Only this PC's picture changes, so online each player picks their own.
struct ImageFilter { const char* id; const char* es; const char* en; bool smooth; int hqx; };
const ImageFilter kImageFilters[] = {
    {"nearest", "Píxeles nítidos", "Sharp pixels", false, 0},
    {"smooth", "Suave", "Smooth", true, 0},
    {"hq2x", "HQ2x", "HQ2x", true, 2},
    {"hq3x", "HQ3x", "HQ3x", true, 3},
    {"hq4x", "HQ4x", "HQ4x", true, 4},
};

// The filter saved as `id`; an unknown one is Sharp pixels.
const ImageFilter& image_filter(const std::string& id) {
    for (const auto& filter : kImageFilters)
        if (id == filter.id) return filter;
    return kImageFilters[0];
}

// Graphics levels (kamo_graphics.h) by their kamo.ini id, as Options lists them.
struct LevelName { const char* id; const char* es; const char* en; };
const LevelName kLevelNames[] = {
    {"auto", "Automática", "Automatic"},
    {"low", "Ligera", "Low"},
    {"balanced", "Equilibrada", "Balanced"},
    {"high", "Alta", "High"},
    {"max", "Máxima", "Maximum"},
    {"custom", "Personalizada", "Custom"},
};

const char* level_name(const std::string& id) {
    for (const auto& level : kLevelNames)
        if (id == level.id) return T(level.es, level.en);
    return "";
}

// ---- performance test --------------------------------------------------------------------
void begin_test(Front& f, bool from_options) {
    f.message.clear();
    f.test_from_options = from_options;
    f.test_settled = false;
    f.test.start(f.rom, f.hqx);
    f.screen = Screen::Test;
}

void end_test(Front& f) {
    f.test.cancel();
    if (f.first_test) {  // done or skipped: a new copy follows "Automatic" and is not asked again
        f.first_test = false;
        save_settings(f.dir, f.settings);
    }
    f.screen = f.test_from_options ? Screen::Options : Screen::Menu;
}

void screen_test(Front& f) {
    using S = PerformanceTest::State;
    const S state = f.test.state();
    if (state == S::Done && !f.test_settled) {
        f.test_settled = true;
        f.settings.measured_graphics = f.test.level();
        apply_graphics(f.settings, f.hqx);  // only "Automatic" follows it at once
        save_settings(f.dir, f.settings);
        f.first_test = false;
        f.entered = g_nav_input;  // the buttons changed: focus the first one
    }
    if (f.play_now && state != S::Running) { end_test(f); return; }  // no button to press
    ImGui::Dummy(ImVec2(0, 20));
    draw_logo(f, 360);
    ImGui::Dummy(ImVec2(0, 16));
    heading(T("Prueba de rendimiento", "Performance test"));
    if (state == S::Running) {
        centered_text(T("KAMO mide lo rápido que tu dispositivo dibuja el juego para elegir el nivel gráfico. Tarda unos "
                        "segundos.",
                        "KAMO measures how fast your device draws the game to choose the graphics level. It takes a "
                        "few seconds."));
        ImGui::Dummy(ImVec2(0, 16));
        const float width = std::min(520.0f, ImGui::GetContentRegionAvail().x);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + center_x(width));
        ImGui::ProgressBar(f.test.progress(), ImVec2(width, 26));
        ImGui::Dummy(ImVec2(0, 16));
        const bool skip = big_button(T("Saltar", "Skip"));
        focus_on_enter(f);
        if (skip || back_pressed()) end_test(f);
        return;
    }
    const bool measured = state == S::Done;
    if (measured) {
        ImGui::PushFont(g_big_font);
        centered_text((std::string(T("Nivel recomendado: ", "Recommended level: ")) + level_name(f.test.level())).c_str(),
                      kGood);
        ImGui::PopFont();
    } else {
        centered_text(T("La prueba no se pudo hacer. Tus ajustes no cambian.",
                        "The test could not run. Your settings do not change."), kBad);
    }
    ImGui::Dummy(ImVec2(0, 6));
    centered_text(T("Puedes cambiarlo o repetir la prueba en Opciones > Imagen.",
                    "You can change it or run the test again in Options > Picture."));
    ImGui::Dummy(ImVec2(0, 12));
    bool leave = back_pressed();
    if (measured && f.settings.graphics != "auto") {  // the player's own choice stays unless they say so
        const bool use = big_button(T("Usar este nivel", "Use this level"));
        focus_on_enter(f);
        if (use) {
            f.settings.graphics = "auto";
            apply_graphics(f.settings, f.hqx);
            save_settings(f.dir, f.settings);
            leave = true;
        }
        if (big_button(T("Dejar mis ajustes", "Keep my settings"))) leave = true;
    } else {
        if (big_button(T("Continuar", "Continue"))) leave = true;
        focus_on_enter(f);
    }
    if (leave) { end_test(f); return; }
    if (big_button(T("Repetir la prueba", "Run it again"))) begin_test(f, f.test_from_options);
}

// Gamepad buttons and triggers a GBA button may use, as input.ini writes them, and their names.
struct PadChoice { const char* source; const char* label; };
const PadChoice kPadChoices[] = {
    {"a", "A / Cross"},         {"b", "B / Circle"},     {"x", "X / Square"},     {"y", "Y / Triangle"},
    {"leftshoulder", "LB / L1"}, {"rightshoulder", "RB / R1"}, {"lefttrigger+", "LT / L2"},
    {"righttrigger+", "RT / R2"}, {"start", "Start"},     {"back", "Back / Select"},
};

std::string pad_label(const std::string& source) {
    for (const auto& c : kPadChoices)
        if (source == c.source) return c.label;
    return source;  // a paddle or another button SDL names
}

void load_pad_buttons(Front& f) {
    for (int b = 0; b < kPadButtonCount; ++b) f.pad[b] = load_pad_button(f.dir, b);
}

// Any button of any open gamepad is held.
bool any_pad_button_held() {
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (!SDL_IsGameController(i)) continue;
        SDL_GameController* pad = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
        if (!pad) continue;
        for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; ++b)
            if (SDL_GameControllerGetButton(pad, SDL_GameControllerButton(b))) return true;
        if (SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000 ||
            SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000)
            return true;
    }
    return false;
}

// Options > Controls waits for a gamepad button (f.capture_pad): the next button or trigger pressed
// becomes that GBA button. The d-pad and the sticks only move (and a stick click opens the game
// menu), so they are not taken; Guide, Esc or a click cancel. True when the event was used up.
bool capture_pad_button(Front& f, const SDL_Event& e) {
    std::string source;
    if (e.type == SDL_CONTROLLERBUTTONDOWN) {
        switch (e.cbutton.button) {
        case SDL_CONTROLLER_BUTTON_GUIDE:
            f.capture_pad = -1;
            f.pad_release_wait = true;
            return true;
        case SDL_CONTROLLER_BUTTON_DPAD_UP: case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
        case SDL_CONTROLLER_BUTTON_LEFTSTICK: case SDL_CONTROLLER_BUTTON_RIGHTSTICK:
            return true;
        default:
            if (const char* name = SDL_GameControllerGetStringForButton(SDL_GameControllerButton(e.cbutton.button)))
                source = name;
        }
    } else if (e.type == SDL_CONTROLLERAXISMOTION && e.caxis.value > 16000 &&
               (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT)) {
        source = std::string(SDL_GameControllerGetStringForAxis(SDL_GameControllerAxis(e.caxis.axis))) + "+";
    } else if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) {
        f.capture_pad = -1;
        return true;
    } else if (e.type == SDL_MOUSEBUTTONDOWN) {
        f.capture_pad = -1;
        return false;
    } else {
        return e.type == SDL_CONTROLLERAXISMOTION;  // sticks moving while waiting: ignored
    }
    if (source.empty()) return true;
    save_pad_button(f.dir, f.capture_pad, source);
    f.pad[f.capture_pad] = source;
    f.capture_pad = -1;
    f.pad_release_wait = true;  // the same press must not also click the row again
    return true;
}

struct LanguageName { Language language; const char* name; };
const LanguageName kLanguageNames[] = {
    {Language::English, "English"}, {Language::Spanish, "Español"}, {Language::Italian, "Italiano"},
    {Language::French, "Français"}, {Language::German, "Deutsch"},
};

void screen_options(Front& f) {
    heading(T("Opciones", "Options"));
    bool changed = false;
    ImGui::BeginChild("opts", ImVec2(0, ImGui::GetContentRegionAvail().y - 70), ImGuiChildFlags_AlwaysUseWindowPadding);
    if (ImGui::BeginTabBar("tabs")) {
        // The same three groups as the in-game menu (F1 / R3): Display, Picture, Sound.
        // "###": an id apart from the text, so this tab and its Language row stay selected when a new
        // language changes every label.
        if (ImGui::BeginTabItem((std::string(T("Pantalla", "Display")) + "###display").c_str())) {
            focus_on_enter(f);  // opened with a gamepad: the selected tab takes the focus
            ImGui::Spacing();
            {   // First of all, and each language by its own name: for a player who cannot read the rest.
                const char* names[1 + std::size(kLanguageNames)] = {T("Automático (el del sistema)", "Automatic (the system's)")};
                int language = 0;
                for (int i = 0; i < int(std::size(kLanguageNames)); ++i) {
                    names[i + 1] = kLanguageNames[i].name;
                    if (f.settings.language == language_code(kLanguageNames[i].language)) language = i + 1;
                }
                ImGui::SetNextItemWidth(choices_width(names, int(std::size(names))));
                if (ImGui::Combo((std::string(T("Idioma", "Language")) + "###language").c_str(), &language, names,
                                 int(std::size(names)))) {
                    f.settings.language = language ? language_code(kLanguageNames[language - 1].language) : "auto";
                    choose_language(f.settings.language);
                    changed = true;
                }
                hint(T("El idioma de los menús y mensajes de KAMO, no el del juego.",
                       "The language of KAMO's menus and messages, not of the game."));
            }
            ImGui::SetNextItemWidth(320);
            changed |= ImGui::SliderInt(T("Tamaño de la ventana", "Window size"), &f.settings.scale, 1, 6, "x%d");
            {
                const char* modes[] = {T("En ventana", "Windowed"), T("Sin bordes", "Borderless"),
                                       T("Exclusiva", "Exclusive")};
                ImGui::SetNextItemWidth(320);
                changed |= ImGui::Combo(T("Pantalla completa", "Full screen"), &f.settings.fullscreen, modes,
                                        int(std::size(modes)));
                hint(T("Sin bordes cambia rápido de ventana. Exclusiva puede ir algo más fluida.",
                       "Borderless switches windows quickly. Exclusive can run a little smoother."));
            }
            changed |= ImGui::Checkbox(T("Mostrar FPS", "Show FPS"), &f.settings.show_fps);
            hint(T("Los fotogramas por segundo, en una esquina (online, también la conexión).",
                   "Frames per second, in a corner (online, the connection too)."));
            ImGui::Spacing();
            ImGui::SeparatorText(T("Avanzado", "Advanced"));
            {   // The graphics device (kamo_gpu.h). "Integrated" is a Windows preference.
                struct Gpu { const char* id; const char* es; const char* en; };
                static const Gpu kGpus[] = {
                    {"auto", "Automática (la dedicada si hay dos)", "Automatic (the dedicated one if there are two)"},
#if defined(_WIN32)
                    {"integrated", "Integrada (ahorro de energía)", "Integrated (power saving)"},
#endif
                    {"software", "Ninguna: solo el procesador", "None: the processor only"},
                };
                const char* gpu_names[std::size(kGpus)];
                int gpu = 0;
                for (int i = 0; i < int(std::size(kGpus)); ++i) {
                    gpu_names[i] = T(kGpus[i].es, kGpus[i].en);
                    if (f.settings.gpu == kGpus[i].id) gpu = i;
                }
                ImGui::SetNextItemWidth(choices_width(gpu_names, int(std::size(kGpus))));
                if (ImGui::Combo(T("Tarjeta gráfica", "Graphics card"), &gpu, gpu_names, int(std::size(kGpus)))) {
                    f.settings.gpu = kGpus[gpu].id;
                    apply_gpu_choice(f.settings.gpu, true);
                    changed = true;
                }
                hint(T("Se aplica al abrir KAMO de nuevo. Si el juego no llega a 60 FPS, prueba otra opción.",
                       "Applies the next time KAMO starts. If the game stays under 60 FPS, try another choice."));
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(T("Imagen", "Picture"))) {
            focus_on_enter(f);
            ImGui::Spacing();
            {
                // One choice for how the picture fills the screen (the same row as the in-game menu's).
                const char* views[] = {
                    T("Original", "Original"),
                    T("Estirada", "Stretched"),
                    T("Panorámica cerca", "Widescreen: near"),
                    T("Panorámica media", "Widescreen: medium"),
                    T("Panorámica lejos", "Widescreen: far"),
                    T("Panorámica muy lejos", "Widescreen: farthest"),
                };
                static_assert(std::size(views) == 2 + std::size(kWidescreenDistances));
                int view = f.settings.widescreen
                               ? 2 + std::clamp(f.settings.widescreen_distance, 0, int(std::size(kWidescreenDistances)) - 1)
                               : f.settings.stretch ? 1 : 0;
                ImGui::SetNextItemWidth(320);
                if (ImGui::Combo(T("Imagen", "Picture"), &view, views, int(std::size(views)))) {
                    f.settings.stretch = view == 1;
                    f.settings.widescreen = view >= 2;
                    if (view >= 2) f.settings.widescreen_distance = view - 2;
                    changed = true;
                }
                hint(T("Original deja franjas a los lados. Estirada las cubre ensanchando la imagen. "
                       "Panorámica (beta) muestra más de cada sala; más lejos se ve más, con píxeles más "
                       "pequeños. Online siempre se juega en Original o Estirada.",
                       "Original keeps the bars at the sides. Stretched covers them with a wider picture. "
                       "Widescreen (beta) shows more of each room; farther shows more, with smaller pixels. "
                       "Online always plays Original or Stretched."));
            }
            {   // One choice for the two settings below (kamo_graphics.h).
                const char* ids[std::size(kLevelNames)];
                const char* labels[std::size(kLevelNames)];
                const std::string automatic = std::string(level_name("auto")) + " (" +
                                              level_name(automatic_level(f.settings, f.hqx).id) + ")";
                int count = 0, current = 0;
                for (const auto& name : kLevelNames) {
                    const GraphicsLevel* level = graphics_level(name.id);
                    if (level && !graphics_level_available(*level, f.hqx)) continue;
                    if (f.settings.graphics == name.id) current = count;
                    ids[count] = name.id;
                    labels[count++] = std::strcmp(name.id, "auto") == 0 ? automatic.c_str() : T(name.es, name.en);
                }
                ImGui::SetNextItemWidth(320);
                if (ImGui::Combo(T("Nivel gráfico", "Graphics level"), &current, labels, count)) {
                    f.settings.graphics = ids[current];
                    apply_graphics(f.settings, f.hqx);
                    changed = true;
                }
                hint(T("Elige a la vez el filtro de imagen y cuántos fotogramas se dibujan. Automática sigue la prueba "
                       "de rendimiento.",
                       "Sets the image filter and how many frames are drawn together. Automatic follows the "
                       "performance test."));
                if (PerformanceTest::available() &&
                    soft_button(T("Probar el rendimiento", "Test performance"), 260))
                    begin_test(f, true);
            }
            const ImageFilter* offered[std::size(kImageFilters)];
            const char* names[std::size(kImageFilters)];
            int count = 0, current = 0;
            for (const auto& filter : kImageFilters) {
                if (filter.hqx && !f.hqx) continue;
                if (f.settings.filter == filter.id) current = count;
                names[count] = T(filter.es, filter.en);
                offered[count++] = &filter;
            }
            ImGui::SetNextItemWidth(320);
            if (ImGui::Combo(T("Filtro de imagen", "Image filter"), &current, names, count)) {
                f.settings.filter = offered[current]->id;
                f.settings.graphics = "custom";
                changed = true;
            }
            if (f.hqx)
                hint(T("HQ2x-HQ4x suavizan los bordes del pixel art y usan más CPU.",
                       "HQ2x-HQ4x smooth the edges of the pixel art and use more CPU."));
            if (ImGui::Checkbox(T("La mitad de los fotogramas", "Half the frames"), &f.settings.half_rate)) {
                f.settings.graphics = "custom";
                changed = true;
            }
            hint(T("Solo al jugar solo: dibuja uno de cada dos fotogramas, para un dispositivo lento. El juego mantiene su "
                   "velocidad.",
                   "Playing alone only: draws one frame of every two, for a slow device. The game keeps its speed."));
            {
                const char* colors[] = {T("Vivos", "Vivid"), T("Game Boy Advance", "Game Boy Advance"),
                                        T("GBA SP (luz frontal)", "GBA SP (front light)"),
                                        T("GBA SP (retroiluminada)", "GBA SP (backlight)")};
                ImGui::SetNextItemWidth(320);
                changed |= ImGui::Combo(T("Colores de pantalla", "Screen colors"), &f.settings.colors, colors,
                                        int(std::size(colors)));
                hint(T("Vivos muestra los colores del juego tal cual. Los demás imitan la pantalla de una "
                       "consola real.",
                       "Vivid shows the game's colors as they are. The others imitate a real console's screen."));
                const char* lines[] = {T("No", "Off"), T("Suaves", "Light"), T("Medias", "Medium"),
                                       T("Fuertes", "Strong")};
                ImGui::SetNextItemWidth(320);
                changed |= ImGui::Combo(T("Líneas de escaneo", "Scanlines"), &f.settings.scanlines, lines,
                                        int(std::size(lines)));
                hint(T("Líneas oscuras finas sobre la imagen, como en una pantalla antigua. Se ven desde el "
                       "doble del tamaño del juego.",
                       "Thin dark lines across the picture, like an old screen. They show from 2x the game's "
                       "size."));
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(T("Sonido", "Sound"))) {
            focus_on_enter(f);
            ImGui::Spacing();
            ImGui::SetNextItemWidth(320);
            changed |= ImGui::SliderInt(T("Volumen", "Volume"), &f.settings.volume, 0, 100, "%d%%");
            hint(T("A 0 no suena nada.", "At 0 there is no sound."));
            changed |= ImGui::Checkbox(T("Sonido mejorado", "Enhanced audio"), &f.settings.enhanced_audio);
            hint(T("Mezcla de alta precisión, sin el siseo de 8 bits.", "High-precision mix, without the 8-bit hiss."));
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(T("Controles", "Controls"))) {
            focus_on_enter(f);  // opened with a gamepad: the selected tab takes the focus
            ImGui::Spacing();
            ImGui::TextDisabled("%s", T("Elige un botón y pulsa la tecla o el botón nuevo.",
                                        "Choose a button, then press the new key or button."));
            if (ImGui::BeginTable("keys", 3, ImGuiTableFlags_RowBg)) {
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 100);
                ImGui::TableSetupColumn(T("Teclado", "Keyboard"), ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn(T("Mando", "Gamepad"), ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableHeadersRow();
                for (int i = 0; i < kButtonCount; ++i) {
                    ImGui::PushID(i);
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(f.keys[i].label);
                    ImGui::TableNextColumn();
                    const std::string label = f.capture_key == i ? T("Pulsa una tecla...", "Press a key...") : f.keys[i].key;
                    if (soft_button(label.c_str(), 220)) { f.capture_key = i; f.capture_pad = -1; }
                    ImGui::TableNextColumn();
                    // kPadButtons are the first rows of the keyboard's (A, B, L, R, Start, Select).
                    if (i < kPadButtonCount && std::strcmp(kPadButtons[i].id, f.keys[i].id) == 0) {
                        const std::string pad = f.capture_pad == i ? T("Pulsa un botón del mando...", "Press a gamepad button...")
                                                                   : pad_label(f.pad[i]);
                        ImGui::PushID("pad");
                        if (soft_button(pad.c_str(), 220) && !f.pad_release_wait) { f.capture_pad = i; f.capture_key = -1; }
                        ImGui::PopID();
                    } else {
                        ImGui::AlignTextToFramePadding();
                        ImGui::TextDisabled("%s", T("Cruceta / stick izquierdo", "D-pad / left stick"));
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            ImGui::Spacing();
            if (soft_button(T("Controles por defecto", "Default controls"), 260)) {
                KeyBinding defaults[kButtonCount];
                default_keys(defaults);
                for (int i = 0; i < kButtonCount; ++i) f.keys[i].key = defaults[i].key;
                save_keys(f.dir, f.keys);
                for (int b = 0; b < kPadButtonCount; ++b) save_pad_button(f.dir, b, kPadButtons[b].source);
                load_pad_buttons(f);
                f.capture_key = f.capture_pad = -1;
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(T("Atajos", "Shortcuts"))) {
            focus_on_enter(f);  // opened with a gamepad: the selected tab takes the focus
            ImGui::Spacing();
            ImGui::TextDisabled("%s", T("Teclas mientras juegas.", "Keys while you play."));
            struct Shortcut { const char* keys; const char* es; const char* en; };
            static const Shortcut shortcuts[] = {
                {"F1 / Esc", "Menú del juego (solo y online)", "Game menu (alone and online)"},
                {"L3 / R3 / Guide", "Menú del juego con mando (pulsa un stick)", "Game menu on a gamepad (click a stick)"},
                {"Alt + Enter", "Pantalla completa", "Full screen"},
                {"Shift + F1..F9", "Guardado rápido en la ranura 1-9 (solo)", "Quick save to slot 1-9 (alone)"},
                {"F2..F9", "Cargar la ranura 2-9 (solo)", "Load slot 2-9 (alone)"},
                {"Shift + P", "Pausa (solo)", "Pause (alone)"},
                {"Tab", "Acelerar mientras la mantienes (solo)", "Fast forward while held (alone)"},
                {"F", "Mostrar FPS (y la conexión, online)", "Show FPS (and the connection, online)"},
            };
            if (ImGui::BeginTable("shortcuts", 2, ImGuiTableFlags_RowBg)) {
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 200);
                ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);
                for (const auto& sc : shortcuts) {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextColored(kPinkActive, "%s", sc.keys);
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(T(sc.es, sc.en));
                }
                ImGui::EndTable();
            }
            ImGui::Spacing();
            ImGui::TextDisabled("%s", T("Online, el menú no pausa la partida.", "Online, the menu does not pause the match."));
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Online")) {
            focus_on_enter(f);  // opened with a gamepad: the selected tab takes the focus
            ImGui::Spacing();
            const char* items[] = {"Auto", "2", "3", "4", "5", "6", "7", "8"};
            int index = f.settings.input_delay ? f.settings.input_delay - 1 : 0;
            ImGui::SetNextItemWidth(200);
            if (ImGui::Combo(T("Retraso de entrada", "Input delay"), &index, items, 8)) {
                f.settings.input_delay = index ? index + 1 : 0;
                changed = true;
            }
            hint(T("Auto (recomendado) se ajusta solo. Menos responde antes, más da menos tirones. Lo decide el "
                   "anfitrión.",
                   "Auto (recommended) adjusts by itself. Lower responds sooner, higher stutters less. The host "
                   "decides."));
            ImGui::Spacing();
            changed |= ImGui::Checkbox(T("Copiar mi progreso online a mi partida de un jugador",
                                         "Copy my online progress to my single-player save"),
                                       &f.settings.copy_online_progress);
            hint(T("Al jugar solo sigues desde lo que avanzaste online. Se guarda una copia de la partida anterior.",
                   "Playing alone goes on from what you did online. A copy of the previous save is kept."));
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(T("Tu Kirby", "Your Kirby"))) {
            focus_on_enter(f);  // opened with a gamepad: the selected tab takes the focus
            ImGui::Spacing();
            ImGui::TextDisabled("%s", T("Tu color en las partidas online.", "Your colour in online matches."));
            const std::uint32_t current = my_kirby_color(f);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const ImVec2 preview = ImGui::GetCursorScreenPos();
            draw_puff_colored(dl, ImVec2(preview.x + 8, preview.y + 4), 5, (SDL_GetTicks() / 400) % 2, current);
            ImGui::Dummy(ImVec2(100, 88));
            ImGui::SameLine();
            ImGui::BeginGroup();
            int column = 0;
            float swatch_w = 116;  // every swatch as wide as the longest name needs
            for (const auto& choice : kColorChoices)
                swatch_w = std::max(swatch_w, std::ceil(ImGui::CalcTextSize(T(choice.es, choice.en)).x) + 42);
            for (const auto& choice : kColorChoices) {
                const bool selected = choice.rgb == current;
                ImGui::PushID(choice.en);
                const ImVec2 at = ImGui::GetCursorScreenPos();
                if (ImGui::InvisibleButton("##c", ImVec2(swatch_w, 34), ImGuiButtonFlags_EnableNav)) {
                    f.settings.kirby_color = choice.rgb == kOriginalColor ? "" : kirby_color_text(choice.rgb);
                    f.kirby_override.clear();  // the choice replaces KAMO_KIRBY_COLOR in this window
                    changed = true;
                }
                const bool hovered = ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
                dl->AddRectFilled(at, ImVec2(at.x + swatch_w, at.y + 34), ImGui::ColorConvertFloat4ToU32(hovered ? kSoftHover : kSoft), 6);
                if (selected) dl->AddRect(at, ImVec2(at.x + swatch_w, at.y + 34), IM_COL32(255, 227, 109, 255), 6, 0, 2);
                const std::uint32_t sw = choice.rgb == kOriginalColor ? 0xFF8CC8 : choice.rgb;
                dl->AddRectFilled(ImVec2(at.x + 8, at.y + 9), ImVec2(at.x + 24, at.y + 25),
                                  IM_COL32((sw >> 16) & 255, (sw >> 8) & 255, sw & 255, 255), 3);
                dl->AddText(ImVec2(at.x + 32, at.y + 6), ImGui::ColorConvertFloat4ToU32(kInk), T(choice.es, choice.en));
                ImGui::PopID();
                if (++column % 4) ImGui::SameLine();
            }
            ImGui::EndGroup();
            ImGui::Spacing();
            if (ImGui::Checkbox(T("Mostrar los nombres de los jugadores (online, beta)",
                                  "Show the players' names (online, beta)"),
                                &f.settings.show_names))
                changed = true;
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(T("Juego", "Game"))) {
            focus_on_enter(f);  // opened with a gamepad: the selected tab takes the focus
            ImGui::Spacing();
            ImGui::TextUnformatted(T("Tu ROM:", "Your ROM:"));
            ImGui::TextDisabled("%s", utf8(f.rom).c_str());
            if (button(T("Cambiar ROM", "Change ROM"), 220)) pick_rom(f);
            if (f.updater.started()) {  // this copy updates itself (Android; Windows without RecompLauncher)
                ImGui::Spacing();
                const char* choices[] = {T("Automáticas", "Install by themselves"),
                                         T("Avisarme y decido yo", "Tell me and I decide")};
                int choice = f.settings.ask_updates ? 1 : 0;
                ImGui::SetNextItemWidth(choices_width(choices, int(std::size(choices))));
                if (ImGui::Combo(T("Actualizaciones", "Updates"), &choice, choices, int(std::size(choices)))) {
                    f.settings.ask_updates = choice == 1;
                    changed = true;
                }
                hint(T("KAMO busca versiones nuevas al abrirse. Para jugar online todos necesitan la misma versión.",
                       "KAMO looks for new versions when it opens. To play online everyone needs the same version."));
            }
            ImGui::Spacing();
            changed |= ImGui::Checkbox(T("Grabar mis partidas (para informar de errores)",
                                         "Record my games (for bug reports)"),
                                       &f.settings.record_games);
            hint(T("Solo al jugar en solitario. Ocupa unos 5 MB por minuto en diagnostics/replays, y KAMO borra las "
                   "grabaciones al cabo de una semana.",
                   "Only when playing alone. It takes about 5 MB a minute in diagnostics/replays, and KAMO deletes "
                   "recordings after a week."));
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::EndChild();
    panel_border();
    if (changed) save_settings(f.dir, f.settings);
    draw_message(f);
    ImGui::SetCursorPos(ImVec2(28, ImGui::GetWindowHeight() - 62));
    if (back_button(T("Volver", "Back"), 140) || back_pressed()) { f.message.clear(); f.screen = Screen::Menu; }
}

// A phone's window has far more pixels than the desktop one for a much smaller screen: the menu is
// laid out about 640 units tall there, as in the desktop window, and drawn that much larger. 1 on a
// PC, where the window is resized instead.
float zoom_of(SDL_Window* window) {
#if defined(KAMO_GLES2)
    int w = 0, h = 0;
    SDL_GetWindowSize(window, &w, &h);
    return std::max(1.0f, float(std::min(w, h)) / 640.0f);
#else
    (void)window;
    return 1.0f;
#endif
}

// Taps arrive as mouse events in window pixels: into the menu's units.
void zoom_event(SDL_Event& e, float zoom) {
    if (zoom <= 1.0f) return;
    const auto scaled = [zoom](Sint32 v) { return Sint32(float(v) / zoom); };
    if (e.type == SDL_MOUSEMOTION) {
        e.motion.x = scaled(e.motion.x);
        e.motion.y = scaled(e.motion.y);
    } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        e.button.x = scaled(e.button.x);
        e.button.y = scaled(e.button.y);
    }
}

// Options > Online: how copying the last saved online match to the single-player save went, shown
// once. The match ran in the process of the menu that started it, and the menu after a game always
// opens in a new process (main.cpp), so the outcome arrives as one word in netplay/online-save.txt.
void note_online_copy(Front& f) {
    const auto file = f.dir / "netplay" / "online-save.txt";
    std::string outcome;
    {
        std::ifstream in(file);
        in >> outcome;
    }
    std::error_code ec;
    std::filesystem::remove(file, ec);
    if (outcome == "copied")
        note(f, T("Tu progreso online se copió a tu partida de un jugador (la anterior, si había, quedó como "
                  ".before-online.bak).",
                  "Your online progress was copied to your single-player save (any previous one is kept as "
                  ".before-online.bak)."));
    else if (outcome == "kept")
        note(f, T("Tu progreso online no se copió: tu partida de un jugador no es la que continuó esa partida "
                  "online. Sigue en la partida online guardada.",
                  "Your online progress was not copied: your single-player save is not the one that online match "
                  "continued. It stays in the saved online match."), true);
    else if (outcome == "failed")
        note(f, std::string(T("Tu progreso online no se pudo copiar a tu partida de un jugador",
                              "Your online progress could not be copied to your single-player save")) +
                    T(" (detalles en ", " (details in ") + KAMO_ONLINE_LOG + ").", true);
}

// The runtime's arguments for the game the menu's settings describe.
void add_game_args(const Front& f, std::vector<std::string>& args, gbarecomp::RunOptions& options) {
    args.push_back("--rom");
    args.push_back(utf8(f.rom));
    args.push_back("--scale");
    args.push_back(std::to_string(f.settings.scale));
    args.push_back("--volume");
    args.push_back(std::to_string(f.settings.volume));
    if (f.settings.fullscreen > 0) args.push_back("--fullscreen=" + std::to_string(f.settings.fullscreen));
    // Screen colors and scanlines (the in-game menu changes them while playing).
    static const char* const kScreens[] = {"raw", "unlit", "frontlit", "backlit"};
    static const int kScanlineStrengths[] = {0, 25, 45, 65};  // as patch gbarecomp-0022
    args.push_back("--screen");
    args.push_back(kScreens[std::clamp(f.settings.colors, 0, 3)]);
    args.push_back("--scanlines");
    args.push_back(f.settings.scanlines > 0 ? "1" : "0");
    if (f.settings.scanlines > 0) {
        args.push_back("--scanline-strength");
        args.push_back(std::to_string(kScanlineStrengths[std::clamp(f.settings.scanlines, 0, 3)]));
    }
    options.show_fps_by_default = f.settings.show_fps;
    // Enhanced audio: the runtime reads it when the game starts (the in-game menu switches it live).
#if defined(_WIN32)
    _putenv_s("GBARECOMP_AUDIO_SHADOW", f.settings.enhanced_audio ? "1" : "0");
#else
    setenv("GBARECOMP_AUDIO_SHADOW", f.settings.enhanced_audio ? "1" : "0", 1);
#endif
    if (f.settings.stretch) {
        args.push_back("--stretch");
        args.push_back("1");
    }
    // Single player only: online matches never get a wider view.
    const bool online = options.netplay && options.netplay->enabled;
    if (f.settings.widescreen && !online) {
        args.push_back("--view-width");
        args.push_back(std::to_string(widescreen_width(f.settings.widescreen_distance)));
    }
    options.half_frame_rate = f.settings.half_rate && !online;
    // Alone, the game window can be reshaped only with Stretch on (online windows always can).
    options.freely_resizable_window = f.settings.stretch;
    // The image filter: --linear-filter is the runtime's, --hqx KAMO's own (main.cpp takes it).
    const ImageFilter& filter = image_filter(f.settings.filter);
    if (filter.smooth) {
        args.push_back("--linear-filter");
        args.push_back("1");
    }
    if (filter.hqx) {
        args.push_back("--hqx");
        args.push_back(std::to_string(filter.hqx));
    }
}

}  // namespace

Language use_language(const std::filesystem::path& dir) {
    apply_language(load_settings(dir).language);
    return g_language;
}

bool run_frontend(std::vector<std::string>& args, gbarecomp::RunOptions& options,
                  const std::filesystem::path& dir, const std::filesystem::path& app_dir, bool play_now) {
    Front f;
    f.dir = dir;
    f.options = &options;
    f.settings = load_settings(dir);
    apply_language(f.settings.language);
    // Developer switch: KAMO_KIRBY_COLOR=RRGGBB gives this window its own Kirby colour (several
    // windows of one PC share kamo.ini). Never saved; a colour picked in Options replaces it.
    if (const char* kc = SDL_getenv("KAMO_KIRBY_COLOR"); kc && kc[0])
        f.kirby_override = std::strlen(kc) == 6 ? kc : "original";
    // HQ2x-HQ4x need GBARecomp's hqx library next to KAMO.exe, where the runtime loads it from.
    // Without it an HQ filter plays as Smooth, its own final scaling; an unknown filter is Sharp
    // pixels. Not saved unless Options changes something.
    std::error_code ec;
#if defined(__ANDROID__)
    f.hqx = false;
#else
    f.hqx = std::filesystem::exists(app_dir / GBARECOMP_HQ2X_MODULE_NAME, ec);
#endif
    const ImageFilter& saved_filter = image_filter(f.settings.filter);
    f.settings.filter = saved_filter.hqx && !f.hqx ? "smooth" : saved_filter.id;
    // A new copy starts on "Automatic", with a performance test once it has its ROM. Whoever already
    // had KAMO keeps their settings, as does a fixed level picked in RecompLauncher before the first start.
    if (f.settings.first_run && (f.settings.graphics == "custom" || f.settings.graphics == "auto")) {
        f.settings.graphics = "auto";
        f.first_test = PerformanceTest::available();
    }
    apply_graphics(f.settings, f.hqx);
    if (f.settings.graphics != "auto") check_graphics(f.settings);  // its HQ filter may be missing
    load_keys(dir, f.keys);
    load_pad_buttons(f);
    if (!lan_test()) std::snprintf(f.name, sizeof(f.name), "%s", f.settings.name.c_str());
    f.lan = lan_test() || f.settings.lan;
    std::snprintf(f.lan_host, sizeof(f.lan_host), "%s", f.settings.lan_host.c_str());
    f.rom = load_rom_path(dir);
    f.screen = check_rom(f.rom).empty() ? Screen::Menu : Screen::Setup;
    f.play_now = play_now;
    // --play: no menu window. A new copy first gets its performance test, which starts the game.
    if (play_now && f.screen == Screen::Menu && !f.first_test) {
        add_game_args(f, args, options);
        return true;
    }
    note_online_copy(f);
    // Under RecompLauncher the launcher installs updates; KAMO does not update itself. Only
    // Windows and Android copies update themselves; on macOS and Linux the update bar never shows.
#if defined(_WIN32)
    const char* launcher = SDL_getenv("RECOMPLAUNCHER");
    if (!(launcher && launcher[0] == '1')) f.updater.start(std::filesystem::exists(app_dir / "unins000.exe"));
#elif defined(__ANDROID__)
    f.updater.start(true);
#endif

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "KAMO: cannot open the menu: %s\n", SDL_GetError());
        return false;
    }
#if defined(__APPLE__)
    // macOS offers OpenGL 3 only as a forward-compatible core profile (3.2 or newer); asked for
    // 3.0 it gives 2.1, SDL refuses that and the menu cannot open.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    const char* glsl_version = "#version 150";
#elif defined(KAMO_GLES2)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    const char* glsl_version = "#version 100";
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    const char* glsl_version = "#version 130";
#endif
    SDL_Window* window = SDL_CreateWindow("KAMO", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 960, 640,
                                          SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_GLContext gl = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!gl) {
        std::fprintf(stderr, "KAMO: cannot open the menu: %s\n", SDL_GetError());
        if (window) SDL_DestroyWindow(window);
        SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER);
        return false;
    }
    SDL_GL_MakeCurrent(window, gl);
    SDL_GL_SetSwapInterval(1);
    SDL_SetWindowMinimumSize(window, 820, 600);
    set_window_icon(window, app_dir / "assets" / "kamo" / "icon.png");

    IMGUI_CHECKVERSION();
    ImGuiContext* context = ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    const auto font = (app_dir / "assets" / "fonts" / "LatoLatin-Bold.ttf").string();
    const auto regular = (app_dir / "assets" / "fonts" / "LatoLatin-Regular.ttf").string();
    if (std::filesystem::exists(font) && std::filesystem::exists(regular)) {
        ImFontConfig sharp;
        sharp.RasterizerDensity = zoom_of(window);
        io.Fonts->AddFontFromFileTTF(regular.c_str(), 21.0f, &sharp);
        g_big_font = io.Fonts->AddFontFromFileTTF(font.c_str(), 26.0f, &sharp);
        g_title_font = io.Fonts->AddFontFromFileTTF(font.c_str(), 38.0f, &sharp);
    } else {
        io.Fonts->AddFontDefault();
        g_big_font = g_title_font = io.Fonts->Fonts[0];
    }
    apply_style();
    ImGui_ImplSDL2_InitForOpenGL(window, gl);
    // Every connected gamepad moves through the menu, not only the first one SDL lists (that one
    // may be a wheel, a virtual pad or one switched off on the sofa).
    ImGui_ImplSDL2_SetGamepadMode(ImGui_ImplSDL2_GamepadMode_AutoAll);
    ImGui_ImplOpenGL3_Init(glsl_version);
    f.logo = load_png(app_dir / "assets" / "kamo" / "logo.png");
    {
        const auto art = app_dir / "assets" / "kamo" / "menu";
        f.art.hero = load_png(art / "hero.png", true);
        f.art.scene = load_png(art / "scene.png", true);
        f.art.wing_left = load_png(art / "wing-left.png", true);
        f.art.wing_right = load_png(art / "wing-right.png", true);
        f.art.button = load_png(art / "button.png", true);
        if (menu_art_ready(f)) {
            g_plate = f.art.button.id;
            apply_night_style();
        }
    }

    while (!f.start_game && !f.quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (f.capture_key >= 0 && e.type == SDL_KEYDOWN) {
                if (e.key.keysym.sym != SDLK_ESCAPE) {
                    f.keys[f.capture_key].key = SDL_GetKeyName(e.key.keysym.sym);
                    save_keys(dir, f.keys);
                }
                f.capture_key = -1;
                continue;
            }
            if (f.capture_pad >= 0 && capture_pad_button(f, e)) continue;
            // Android slows down an app left in the background, and the test with it: start it over.
            if (e.type == SDL_APP_DIDENTERBACKGROUND && f.test.state() == PerformanceTest::State::Running)
                f.test.cancel();
            if (e.type == SDL_APP_DIDENTERFOREGROUND && f.screen == Screen::Test &&
                f.test.state() == PerformanceTest::State::Idle)
                begin_test(f, f.test_from_options);
            zoom_event(e, zoom_of(window));
            ImGui_ImplSDL2_ProcessEvent(&e);
            const bool pad = e.type == SDL_CONTROLLERBUTTONDOWN ||
                             (e.type == SDL_CONTROLLERAXISMOTION && std::abs(e.caxis.value) > 16000);
            if (pad || e.type == SDL_KEYDOWN) {
                g_nav_input = true;
                g_pad_input = pad;
            } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL) {
                g_nav_input = false;
                g_pad_input = false;
            }
            if (e.type == SDL_QUIT) f.quit = true;
            if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE) f.quit = true;
        }
        if (f.np && f.np->pump) f.np->pump(f.np->ctx);
        // While Options waits for a gamepad button, and until the one taken is let go, the gamepad
        // does not move through the menu: that press must not also click a row.
        if (f.pad_release_wait && !any_pad_button_held()) f.pad_release_wait = false;
        if (f.capture_pad >= 0 || f.pad_release_wait) io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
        else io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

        g_nav_busy = f.capture_key >= 0 || f.capture_pad >= 0 || io.WantTextInput ||
                     ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        if (const float zoom = zoom_of(window); zoom > 1.0f) {
            io.DisplaySize = ImVec2(io.DisplaySize.x / zoom, io.DisplaySize.y / zoom);
            io.DisplayFramebufferScale = ImVec2(io.DisplayFramebufferScale.x * zoom, io.DisplayFramebufferScale.y * zoom);
        }
        ImGui::NewFrame();
        drop_lost_pad_keyboard();
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("KAMO", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
        if (f.first_test && f.screen == Screen::Menu) begin_test(f, false);
        else if (f.play_now && f.screen == Screen::Menu) f.start_game = true;
        if (f.screen != Screen::Menu) draw_backdrop(f);
        if (f.screen != f.shown) {
            f.came_from = f.shown;
            f.shown = f.screen;
            f.entered = g_nav_input;
        }
        // Every screen but the title one is a centred page, at most 1100 x 860: on a big or
        // full-screen window the panels stay together in the middle instead of spreading out.
        const bool page = f.screen != Screen::Menu;
        if (page) {
            const ImVec2 avail = io.DisplaySize;
            const ImVec2 size(std::min(avail.x, 1100.0f), std::min(avail.y, 860.0f));
            ImGui::SetCursorPos(ImVec2(std::floor((avail.x - size.x) / 2), std::floor((avail.y - size.y) / 2)));
            ImGui::BeginChild("##page", size, ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_NavFlattened,
                              ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
                                  ImGuiWindowFlags_NoScrollWithMouse);
        }
        switch (f.screen) {
        case Screen::Setup: screen_setup(f); break;
        case Screen::Menu: screen_menu(f); break;
        case Screen::Online: screen_online(f); break;
        case Screen::Create: screen_create(f); break;
        case Screen::Room: screen_room(f); break;
        case Screen::Options: screen_options(f); break;
        case Screen::Test: screen_test(f); break;
        }
        if (page) ImGui::EndChild();
        f.entered = false;
        ImGui::End();
        ImGui::Render();
        glViewport(0, 0, int(io.DisplaySize.x * io.DisplayFramebufferScale.x),
                   int(io.DisplaySize.y * io.DisplayFramebufferScale.y));
        glClearColor(kBackground.x, kBackground.y, kBackground.z, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
    }
    if (!f.start_game) leave_room(f);

    if (f.logo.id) glDeleteTextures(1, &f.logo.id);
    for (Texture* t : {&f.art.hero, &f.art.scene, &f.art.wing_left, &f.art.wing_right, &f.art.button})
        if (t->id) glDeleteTextures(1, &t->id);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext(context);
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(window);
    SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER);
    if (!f.start_game) return false;

    add_game_args(f, args, options);
    return true;
}

void close_online(int result) {
    if (!g_lobby_opened) return;
    g_lobby_opened = false;
    online_log("match ended (exit code %d); leaving the lobby", result);
    recomp_netplay_host_disconnect();
}

}  // namespace kamo
