#include "kamo_game_menu.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "kamo_frontend.h"
#include "kamo_settings.h"
#include "launcher_theme_overrides.h"
#include "recomp_runtime_ui.h"

namespace kamo {
namespace {

std::filesystem::path g_dir;  // kamo.ini's folder
Language g_language = Language::English;

// The footer GBARecomp's menu builds, and the same in plain words.
constexpr const char* kFooter = "Select  Select    Back  Back    D-pad / Arrows  Navigate";

// English text of GBARecomp's menu -> Spanish.
const std::unordered_map<std::string, const char*>& spanish_texts() {
    static const std::unordered_map<std::string, const char*> texts = {
        {"Game settings", "Menú del juego"},
        {"Settings", "Menú"},
        {"Display", "Pantalla"},
        {"Graphics", "Imagen"},
        {"Audio", "Sonido"},
        {"System", "Partida"},
        {"Shortcuts", "Atajos"},
        {"Resume", "Seguir jugando"},
        {"< Back", "< Volver"},
        {"On", "Sí"},
        {"Off", "No"},
        {"Unavailable", "No disponible"},
        {"(not set)", "(vacío)"},
        {"Applied", "Aplicado"},
        {"Done", "Hecho"},
        {"Saved", "Guardado"},
        {"Press again to confirm", "Pulsa otra vez para confirmar"},
        {"Press again to quit", "Pulsa otra vez para salir"},
        {"Press again for the launcher", "Pulsa otra vez para volver al menú"},
        // Display
        {"Fullscreen", "Pantalla completa"},
        {"Choose windowed or fullscreen output.", "En ventana o a pantalla completa."},
        {"Windowed", "En ventana"},
        {"Borderless", "Sin bordes"},
        {"Exclusive", "Exclusiva"},
        {"Window scale", "Tamaño de la ventana"},
        {"Resize the window in native-size steps.", "En pasos del tamaño original."},
        {"Show FPS", "Mostrar FPS"},
        {"Frames shown per second, in a corner of the screen.",
         "Los fotogramas por segundo, en una esquina de la pantalla."},
        {"Stretch to fill the screen (16:9)", "Estirar para llenar la pantalla (16:9)"},
        {"Covers the bars at the sides of a 16:9 screen; the picture looks wider.",
         "Cubre las franjas de los lados en una pantalla 16:9; la imagen se ve más ancha."},
        {"Image filter", "Filtro de imagen"},
        {"HQ2x-HQ4x round off the edges of the pixel art and use more CPU.",
         "HQ2x-HQ4x redondean los bordes del pixel art y usan más CPU."},
        {"Sharp pixels", "Píxeles nítidos"},
        {"Half the frames", "La mitad de los fotogramas"},
        {"Draws one frame of every two, for a slow device. The game keeps its speed; movement looks less smooth.",
         "Dibuja uno de cada dos fotogramas, para un dispositivo lento. El juego mantiene su velocidad; el movimiento "
         "se ve menos fluido."},
        {"Picture", "Imagen"},
        {"Screen colors", "Colores de pantalla"},
        {"Vivid", "Vivos"},
        {"Game Boy Advance", "Game Boy Advance"},
        {"GBA SP (front light)", "GBA SP (luz frontal)"},
        {"GBA SP (backlight)", "GBA SP (retroiluminada)"},
        {"Vivid shows the game's colors as they are. The others imitate the colors of a real "
         "console's screen.",
         "Vivos muestra los colores del juego tal cual. Los demás imitan la pantalla de una consola real."},
        {"Scanlines", "Líneas de escaneo"},
        {"Light", "Suaves"},
        {"Medium", "Medias"},
        {"Strong", "Fuertes"},
        {"Thin dark lines across the picture, like an old screen. They show from 2x the "
         "game's size.",
         "Líneas oscuras finas sobre la imagen, como en una pantalla antigua. Se ven desde el doble "
         "del tamaño del juego."},
        {"Original", "Original"},
        {"Stretched", "Estirada"},
        {"Widescreen: near", "Panorámica cerca"},
        {"Widescreen: medium", "Panorámica media"},
        {"Widescreen: far", "Panorámica lejos"},
        {"Widescreen: farthest", "Panorámica muy lejos"},
        {"Original keeps the bars at the sides. Stretched covers them with a wider picture. "
         "Widescreen shows more of each room; farther shows more, with smaller pixels.",
         "Original deja franjas a los lados. Estirada las cubre ensanchando la imagen. "
         "Panorámica muestra más de cada sala; más lejos se ve más, con píxeles más pequeños."},
        {"Original keeps the bars at the sides. Stretched covers them with a wider picture.",
         "Original deja franjas a los lados. Estirada las cubre ensanchando la imagen."},
        {"Smooth", "Suave"},
        {"Resolution scale", "Escala de resolución"},
        {"View mode", "Vista"},
        {"Native", "Original"},
        // Audio
        {"Enable or mute game audio output.", "Activa o silencia el sonido del juego."},
        {"Volume", "Volumen"},
        {"Set the in-game mixer volume.", "El volumen del juego."},
        {"Enhanced audio", "Sonido mejorado"},
        {"High-precision mix, without the 8-bit hiss.", "Mezcla de alta precisión, sin el siseo de 8 bits."},
        // System
        {"Resume game", "Seguir jugando"},
        {"Close settings and return to the game.", "Cierra el menú y vuelve al juego."},
        {"State slot", "Ranura"},
        {"The slot Save state and Load state use.", "La que usan Guardar y Cargar."},
        {"Save state", "Guardar en la ranura"},
        {"Save the current state.", "Guarda la partida tal como está en la ranura elegida."},
        {"Load state", "Cargar la ranura"},
        {"Load the current state slot.", "Vuelve a la partida guardada en la ranura elegida."},
        {"Slot used by Save state and Load state (slots 1-9 also have function-key shortcuts).",
         "La que usan Guardar y Cargar."},
        {"Save the current position to this slot.", "Guarda la partida tal como está en esta ranura."},
        {"Restore the selected state slot.", "Vuelve a la partida guardada en esta ranura."},
        {"Input", "Controles"},
        {"Pause in menu", "Pausar con el menú abierto"},
        // Online match menu
        {"Online match", "Partida online: el juego sigue en marcha"},
        {"Save and leave", "Guardar y salir"},
        {"Saves the online match and returns to the menu. Press twice.",
         "Guarda la partida online y vuelve al menú. Púlsalo dos veces."},
        {"Press again to save and leave", "Pulsa otra vez para guardar y salir"},
        {"Hold the game while a menu is open.", "El juego se detiene mientras el menú está abierto."},
        {"Reset game", "Reiniciar el juego"},
        {"Reset the emulated machine.", "Vuelve a empezar desde el encendido."},
        {"Back to main menu", "Volver al menú principal"},
        {"Select twice within 3 seconds to leave the game.",
         "Púlsalo dos veces en 3 segundos para salir del juego."},
        // Shortcuts (KAMO's own rows below)
        {"Game menu (alone and online)", "Menú del juego (solo y online)"},
        {"Game menu on a gamepad (click a stick)", "Menú del juego con mando (pulsa un stick)"},
        {"Full screen", "Pantalla completa"},
        {"Quick save to slot 1-9", "Guardado rápido en la ranura 1-9"},
        {"Load slot 2-9", "Cargar la ranura 2-9"},
        {"Pause", "Pausa"},
        {"Fast forward while held", "Acelerar mientras la mantienes"},
        {"Show FPS (and the connection, online)", "Mostrar FPS (y la conexión, online)"},
        // Controls (KAMO's own rows below)
        {"Keyboard", "Teclado"},
        {"Gamepad", "Mando"},
        {"Keyboard key for this GBA button. Changes at once; the arrows move.",
         "Tecla para este botón de la GBA. Cambia al momento; las flechas mueven."},
        {"Gamepad button for this GBA button. Changes at once; the d-pad and the left stick move.",
         "Botón del mando para este botón de la GBA. Cambia al momento; la cruceta y el stick izquierdo mueven."},
        {"Default controls", "Controles por defecto"},
        {"Keyboard and gamepad back to their defaults (A = Z, B = X).",
         "Teclado y mando como venían (A = Z, B = X)."},
        {"Other", "Otra"},
        {"Space", "Espacio"},
        {"Right Shift", "Shift derecho"},
        {"Left Shift", "Shift izquierdo"},
        {"Backspace", "Retroceso"},
        {"Right Ctrl", "Ctrl derecho"},
    };
    return texts;
}

const char* translate(const char* text) {
    if (!text || !text[0]) return nullptr;
    if (std::strcmp(text, "OPEN") == 0) return "";  // action rows show no value
    if (std::strcmp(text, kFooter) == 0) {
        switch (g_language) {
        case Language::Spanish: return "Enter / A: elegir    Esc / B: volver    Flechas / cruceta: moverse";
        case Language::Italian: return "Invio / A: scegli    Esc / B: torna    Frecce / croce: muovi";
        case Language::French: return "Entrée / A : choisir    Échap / B : retour    Flèches / croix : bouger";
        case Language::German: return "Enter / A: wählen    Esc / B: zurück    Pfeiltasten / Steuerkreuz: bewegen";
        case Language::English: break;
        }
        return "Enter / A: select    Esc / B: back    Arrows / D-pad: move";
    }
    if (g_language != Language::Spanish) return translated_text(g_language, text);
    const auto& texts = spanish_texts();
    const auto found = texts.find(text);
    return found == texts.end() ? nullptr : found->second;
}

// Options > Shortcuts, as rows of the in-game menu's Shortcuts page (nothing to change there).
struct Shortcut { const char* key; const char* keys; const char* what; };
const Shortcut kShortcuts[] = {
    {"kamo.shortcut.menu", "F1 / Esc", "Game menu (alone and online)"},
    {"kamo.shortcut.pad", "L3 / R3 / Guide", "Game menu on a gamepad (click a stick)"},
    {"kamo.shortcut.full", "Alt + Enter", "Full screen"},
    {"kamo.shortcut.save", "Shift + F1..F9", "Quick save to slot 1-9"},
    {"kamo.shortcut.load", "F2..F9", "Load slot 2-9"},
    {"kamo.shortcut.pause", "Shift + P", "Pause"},
    {"kamo.shortcut.fast", "Tab", "Fast forward while held"},
    {"kamo.shortcut.fps", "F", "Show FPS (and the connection, online)"},
};

// Controls: the GBA buttons a player may move, on the keyboard (keybinds.ini [player1], SDL key
// names, the same file Options > Controls writes) and on a gamepad (input.ini [mapping], SDL
// gamepad sources). The game re-reads both as soon as a row changes (keys "input.*").
// The gamepad rows are kPadButtons (kamo_settings.h), in the same order.
struct ControlButton { const char* id; const char* label; const char* key; };
const ControlButton kControls[] = {
    {"a", "A", "Z"},
    {"b", "B", "X"},
    {"l", "L", "C"},
    {"r", "R", "V"},
    {"start", "Start", "Return"},
    {"select", "Select", "Right Shift"},
};
constexpr std::size_t kControlCount = std::size(kControls);
static_assert(kControlCount == std::size_t(kPadButtonCount), "keyboard and gamepad rows must match");

// Choices: the keys and gamepad buttons on offer, then "Other" (a key chosen in Options).
const char* const kKeyNames[] = {"Z", "X", "C", "V", "A", "S", "D", "Q", "W", "E",
                                 "Space", "Return", "Right Shift", "Left Shift", "Backspace", "Right Ctrl"};
const char* const kKeyLabels[] = {"Z", "X", "C", "V", "A", "S", "D", "Q", "W", "E",
                                  "Space", "Enter", "Right Shift", "Left Shift", "Backspace", "Right Ctrl", "Other"};
const char* const kPadNames[] = {"a", "b", "x", "y", "leftshoulder", "rightshoulder",
                                 "lefttrigger+", "righttrigger+", "start", "back"};
const char* const kPadLabels[] = {"A / Cross", "B / Circle", "X / Square", "Y / Triangle", "LB / L1", "RB / R1",
                                  "LT / L2", "RT / R2", "Start", "Back / Select", "Other"};
constexpr int kKeyOther = static_cast<int>(std::size(kKeyNames));
constexpr int kPadOther = static_cast<int>(std::size(kPadNames));

constexpr const char* kKeyPrefix = "input.kamo.key.";
constexpr const char* kPadPrefix = "input.kamo.pad.";
constexpr const char* kResetKey = "input.kamo.reset";

std::string g_item_keys[kControlCount * 2];

std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// The control a menu key names: its index, and whether it is the gamepad row.
int control_of(const char* key, bool& pad) {
    if (!key) return -1;
    const char* id = nullptr;
    if (std::strncmp(key, kKeyPrefix, std::strlen(kKeyPrefix)) == 0) { pad = false; id = key + std::strlen(kKeyPrefix); }
    else if (std::strncmp(key, kPadPrefix, std::strlen(kPadPrefix)) == 0) { pad = true; id = key + std::strlen(kPadPrefix); }
    else return -1;
    for (std::size_t i = 0; i < kControlCount; ++i)
        if (std::strcmp(id, kControls[i].id) == 0) return static_cast<int>(i);
    return -1;
}

// input.ini: the gamepad source of control `c` (kamo_settings.h).
std::string pad_source(std::size_t c) { return load_pad_button(g_dir, static_cast<int>(c)); }
void set_pad_source(std::size_t c, const std::string& value) { save_pad_button(g_dir, static_cast<int>(c), value); }

int menu_get(const char* key, int* out) {
    bool pad = false;
    const int c = control_of(key, pad);
    if (c < 0 || !out) return 0;
    if (pad) {
        const auto source = pad_source(static_cast<std::size_t>(c));
        *out = kPadOther;
        for (int i = 0; i < kPadOther; ++i)
            if (source == kPadNames[i]) *out = i;
    } else {
        KeyBinding keys[kButtonCount];
        load_keys(g_dir, keys);
        *out = kKeyOther;
        for (const auto& k : keys)
            if (std::strcmp(k.id, kControls[c].id) == 0)
                for (int i = 0; i < kKeyOther; ++i)
                    if (lower(k.key) == lower(kKeyNames[i])) *out = i;
    }
    return 1;
}

int menu_set(const char* key, int value) {
    bool pad = false;
    const int c = control_of(key, pad);
    if (c < 0) return 0;
    if (pad) {
        if (value >= 0 && value < kPadOther) set_pad_source(static_cast<std::size_t>(c), kPadNames[value]);
    } else if (value >= 0 && value < kKeyOther) {
        KeyBinding keys[kButtonCount];
        load_keys(g_dir, keys);
        for (auto& k : keys)
            if (std::strcmp(k.id, kControls[c].id) == 0) k.key = kKeyNames[value];
        save_keys(g_dir, keys);
    }
    return 1;  // "Other" stays as it is: a key chosen in Options > Controls
}

void reset_controls() {
    KeyBinding keys[kButtonCount];
    load_keys(g_dir, keys);
    for (auto& k : keys)
        for (const auto& c : kControls)
            if (std::strcmp(k.id, c.id) == 0) k.key = c.key;
    save_keys(g_dir, keys);
    for (std::size_t c = 0; c < kControlCount; ++c) set_pad_source(c, kPadButtons[c].source);
}

RecompRuntimeUiItem g_items[std::size(kShortcuts) + kControlCount * 2 + 1];

int menu_action(const char* key) {
    if (key && std::strcmp(key, kResetKey) == 0) { reset_controls(); return 1; }
    return key && std::strncmp(key, "kamo.shortcut.", 14) == 0;  // shortcut rows do nothing
}

// A setting changed in the in-game menu: kamo.ini keeps it for the next game.
void menu_changed(const char* key, int value) {
    if (!key) return;
    Settings s = load_settings(g_dir);
    if (std::strcmp(key, RECOMP_RUNTIME_UI_KEY_FULLSCREEN) == 0) s.fullscreen = std::clamp(value, 0, 2);
    else if (std::strcmp(key, "display.fps_readout") == 0) s.show_fps = value != 0;
    else if (std::strcmp(key, "audio.enhanced") == 0) s.enhanced_audio = value != 0;
    else if (std::strcmp(key, "display.colors") == 0) s.colors = std::clamp(value, 0, 3);
    else if (std::strcmp(key, "display.scanlines") == 0) s.scanlines = std::clamp(value, 0, 3);
    else if (std::strcmp(key, RECOMP_RUNTIME_UI_KEY_WINDOW_SCALE) == 0) s.scale = std::clamp(value, 1, 6);
    else if (std::strcmp(key, RECOMP_RUNTIME_UI_KEY_VOLUME) == 0) s.volume = std::clamp(value, 0, 100);
    else if (std::strcmp(key, "display.stretch") == 0) s.stretch = value != 0;
    else if (std::strcmp(key, "display.view") == 0) {  // Original, Stretched, then the distances
        s.stretch = value == 1;
        s.widescreen = value >= 2;
        if (value >= 2) s.widescreen_distance = value - 2;
    }
    else if (std::strcmp(key, "display.image_filter") == 0) {
        static const char* const ids[] = {"nearest", "smooth", "hq2x", "hq3x", "hq4x"};
        s.filter = ids[std::clamp(value, 0, 4)];
        s.graphics = "custom";
    } else if (std::strcmp(key, "display.half_rate") == 0) {
        s.half_rate = value != 0;
        s.graphics = "custom";
    } else {
        return;
    }
    save_settings(g_dir, s);
}

}  // namespace

void setup_game_menu(gbarecomp::RunOptions& options, const std::filesystem::path& dir,
                     const std::filesystem::path& app_dir) {
    g_dir = dir;
    g_language = use_language(dir);
    recomp_runtime_ui_set_translator(translate);
    // KAMO's menu colours over GBARecomp's GBA theme, and the menu's font.
    launcher_theme_load_game_overrides((app_dir / "assets" / "kamo" / "menu" / "game-menu-theme.ini").string().c_str());
    static const std::string font = (app_dir / "assets" / "fonts" / "LatoLatin-Bold.ttf").string();
    gbarecomp::set_runtime_ui_font(font.c_str());

    std::size_t n = 0;
    for (std::size_t i = 0; i < kControlCount * 2; ++i) {
        const bool pad = i >= kControlCount;
        const ControlButton& c = kControls[i % kControlCount];
        g_item_keys[i] = std::string(pad ? kPadPrefix : kKeyPrefix) + c.id;
        RecompRuntimeUiItem& item = g_items[n++];
        item = {};
        item.key = g_item_keys[i].c_str();
        item.section = pad ? "Gamepad" : "Keyboard";
        item.label = c.label;
        item.description = pad ? "Gamepad button for this GBA button. Changes at once; the d-pad and the left stick move."
                               : "Keyboard key for this GBA button. Changes at once; the arrows move.";
        item.type = RECOMP_RUNTIME_UI_CHOICE;
        item.minimum = 0;
        item.maximum = pad ? kPadOther : kKeyOther;
        item.step = 1;
        item.choices = pad ? kPadLabels : kKeyLabels;
        item.choice_count = pad ? std::size(kPadLabels) : std::size(kKeyLabels);
    }
    {
        RecompRuntimeUiItem& item = g_items[n++];
        item = {};
        item.key = kResetKey;
        item.section = "Gamepad";
        item.label = "Default controls";
        item.description = "Keyboard and gamepad back to their defaults (A = Z, B = X).";
        item.type = RECOMP_RUNTIME_UI_ACTION;
    }
    for (std::size_t i = 0; i < std::size(kShortcuts); ++i) {
        RecompRuntimeUiItem& item = g_items[n++];
        item = {};
        item.key = kShortcuts[i].key;
        item.section = "Shortcuts";
        item.label = kShortcuts[i].keys;
        item.description = kShortcuts[i].what;
        item.type = RECOMP_RUNTIME_UI_ACTION;
    }
    options.ui_extra_items = g_items;
    options.ui_extra_item_count = n;
    options.ui_get = menu_get;
    options.ui_set = menu_set;
    options.ui_action = menu_action;
    options.ui_changed = menu_changed;
}

}  // namespace kamo
