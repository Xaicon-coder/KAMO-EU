#include "bios_hle.h"
#include "multiplayer_launch.h"
#include "multiplayer_match.h"
#include "multiplayer_pacing.h"
#include "host_window.h"
#include "gba_bios.h"
#include "sha1.h"
#include "hq2x_filter.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#if defined(GBARECOMP_RUNTIME_UI)
#include "recomp_runtime_ui.h"
#endif

namespace gbarecomp {
namespace {
void configure_save(gba::GbaSave& save,const SaveConfiguration& config) {
    switch (config.type) {
    case gba::SaveType::SRAM: save.configure_sram(config.size); break;
    case gba::SaveType::EEPROM: save.configure_eeprom(config.size); break;
    case gba::SaveType::Flash512:
    case gba::SaveType::Flash1M: save.configure_flash(config.size); break;
    default: throw std::invalid_argument("netplay cartridge save type is not configured");
    }
}
void load_owner_save(gba::GbaSave& save,const std::filesystem::path& path) {
    if (!std::filesystem::exists(path)) return; // new cartridge
    std::ifstream input(path,std::ios::binary|std::ios::ate);
    if (!input) throw std::runtime_error("cannot open player's save: "+path.string());
    const auto size=input.tellg();
    if (size<=0 || size>128*1024) throw std::runtime_error("invalid player save length");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))
        throw std::runtime_error("cannot read player's save");
    const bool loaded=save.flash_enabled() ? save.load_flash_bytes(bytes.data(),bytes.size()) :
        save.sram_enabled() ? save.load_sram_bytes(bytes.data(),bytes.size()) :
        save.load_eeprom_bytes(bytes.data(),bytes.size());
    if (!loaded) throw std::runtime_error("player save does not fit the cartridge");
    save.clear_dirty();
}
// A cartridge save chip's bytes, the counterpart of load_owner_save.
std::vector<std::uint8_t> owner_save_bytes(const gba::GbaSave& save) {
    return save.flash_enabled() ? save.flash_bytes() : save.sram_enabled() ? save.sram_bytes() : save.eeprom_bytes();
}
#if defined(GBARECOMP_RUNTIME_UI)
// KAMO: the online menu (F1, Esc, a stick click, Guide): the same menu as alone, with
// only what changes this PC (display, sound), the shortcuts and "Save and leave". The match
// cannot pause; it keeps running underneath while the menu holds this player's buttons.
constexpr const char* kOnlineFpsKey="display.fps_readout";
constexpr const char* kOnlineStretchKey="display.stretch";
constexpr const char* kOnlineFilterKey="display.image_filter";
constexpr const char* kOnlineLeaveKey="netplay.save_and_leave";

struct OnlineMenu {
    HostWindow* window=nullptr;
    const GbaNetplayBoot* boot=nullptr;
    RecompRuntimeUi* ui=nullptr;
    bool leave=false;   // "Save and leave" confirmed; the loop acts on it
    std::vector<RecompRuntimeUiItem> extras;
    RecompRuntimeUiStandardConfig config{};  // outlives the menu, as recomp-ui asks
    ~OnlineMenu() {
        if (!ui) return;
        if (window) window->set_runtime_ui(nullptr);
        recomp_runtime_ui_destroy(ui);
    }
};

int online_menu_get(void* opaque,const RecompRuntimeUiItem* item,int* out) {
    auto* m=static_cast<OnlineMenu*>(opaque);
    if (!m || !item || !out) return 0;
    HostWindow& w=*m->window;
    if (!std::strcmp(item->key,RECOMP_RUNTIME_UI_KEY_FULLSCREEN)) *out=w.fullscreen();
    else if (!std::strcmp(item->key,RECOMP_RUNTIME_UI_KEY_WINDOW_SCALE)) *out=w.window_scale();
    else if (!std::strcmp(item->key,RECOMP_RUNTIME_UI_KEY_AUDIO)) *out=w.audio_enabled();
    else if (!std::strcmp(item->key,RECOMP_RUNTIME_UI_KEY_VOLUME)) *out=w.volume();
    else if (!std::strcmp(item->key,kOnlineFpsKey)) *out=w.fps_readout();
    else if (!std::strcmp(item->key,kOnlineStretchKey)) *out=w.stretch();
    else if (!std::strcmp(item->key,kOnlineFilterKey))  // 0 sharp, 1 smooth, 2-4 HQ2x-HQ4x
        *out=hqx_scale()>=2 ? int(hqx_scale()) : w.linear_filter() ? 1 : 0;
    else if (m->boot->ui_get) return m->boot->ui_get(item->key,out);
    else return 0;
    return 1;
}

int online_menu_set(void* opaque,const RecompRuntimeUiItem* item,int value) {
    auto* m=static_cast<OnlineMenu*>(opaque);
    if (!m || !item) return 0;
    HostWindow& w=*m->window;
    if (!std::strcmp(item->key,RECOMP_RUNTIME_UI_KEY_FULLSCREEN)) w.set_fullscreen(value);
    else if (!std::strcmp(item->key,RECOMP_RUNTIME_UI_KEY_WINDOW_SCALE)) w.adjust_scale(value-w.window_scale());
    else if (!std::strcmp(item->key,RECOMP_RUNTIME_UI_KEY_AUDIO)) w.set_audio_enabled(value!=0);
    else if (!std::strcmp(item->key,RECOMP_RUNTIME_UI_KEY_VOLUME)) w.set_volume(value);
    else if (!std::strcmp(item->key,kOnlineFpsKey)) w.set_fps_readout(value!=0);
    else if (!std::strcmp(item->key,kOnlineStretchKey)) w.set_stretch(value!=0);
    else if (!std::strcmp(item->key,kOnlineFilterKey)) {
        // Only this PC's picture changes. HQx needs gbarecomp-hqx.dll; without it, Smooth.
        if (value>=2 && !set_hqx_scale(unsigned(value))) value=1;
        if (value<2) set_hqx_scale(0);
        w.set_linear_filter(value>=1);
    } else if (m->boot->ui_set && m->boot->ui_set(item->key,value)) {
        // The game's own rows; its controls are this PC's only and apply at once.
        if (!std::strncmp(item->key,"input.",6)) w.reload_input_bindings();
        return 1;
    } else return 0;
    int now=0;  // kamo.ini keeps the setting for the next game
    if (m->boot->ui_changed && online_menu_get(opaque,item,&now)) m->boot->ui_changed(item->key,now);
    return 1;
}

int online_menu_action(void* opaque,const RecompRuntimeUiItem* item) {
    auto* m=static_cast<OnlineMenu*>(opaque);
    if (!m || !item) return 0;
    if (!std::strcmp(item->key,RECOMP_RUNTIME_UI_KEY_RESUME)) { recomp_runtime_ui_close(m->ui); return 1; }
    if (!std::strcmp(item->key,kOnlineLeaveKey)) {
        if (!recomp_runtime_ui_confirm(m->ui,item,"Press again to save and leave")) return 0;
        m->leave=true;
        recomp_runtime_ui_close(m->ui);
        return 1;
    }
    // The game's own rows (KAMO's controls; its shortcut list does nothing).
    if (m->boot->ui_action && m->boot->ui_action(item->key)) {
        if (!std::strncmp(item->key,"input.",6)) m->window->reload_input_bindings();
    }
    return 1;
}

void open_online_menu(OnlineMenu& m,HostWindow& window,const GbaNetplayBoot& boot) {
    m.window=&window; m.boot=&boot;
    static const char* const filters[]={"Sharp pixels","Smooth","HQ2x","HQ3x","HQ4x"};
    m.extras={
        {kOnlineFpsKey,"Display","Show FPS","Frames shown per second, in a corner of the screen.",
         RECOMP_RUNTIME_UI_BOOL,0,1,1,nullptr,0,nullptr},
        {kOnlineStretchKey,"Display","Stretch to fill the screen (16:9)",
         "Covers the bars at the sides of a 16:9 screen; the picture looks wider.",
         RECOMP_RUNTIME_UI_BOOL,0,1,1,nullptr,0,nullptr},
        {kOnlineFilterKey,"Display","Image filter","HQ2x-HQ4x round off the edges of the pixel art and use more CPU.",
         RECOMP_RUNTIME_UI_CHOICE,0,4,1,filters,5,nullptr},
        {kOnlineLeaveKey,"System","Save and leave",
         "Saves the online match and returns to the menu. Press twice.",
         RECOMP_RUNTIME_UI_ACTION,0,0,0,nullptr,0,nullptr},
    };
    if (boot.ui_extra_items && boot.ui_extra_item_count) {
        const auto* game=static_cast<const RecompRuntimeUiItem*>(boot.ui_extra_items);
        m.extras.insert(m.extras.end(),game,game+boot.ui_extra_item_count);
    }
    auto& c=m.config;
    c.menu.title=boot.title.c_str();
    c.menu.subtitle="Online match";
    c.menu.theme="gba";
    c.menu.callbacks.context=&m;
    c.menu.callbacks.get_value=online_menu_get;
    c.menu.callbacks.set_value=online_menu_set;
    c.menu.callbacks.run_action=online_menu_action;
    c.features=RECOMP_RUNTIME_UI_STANDARD_FULLSCREEN|RECOMP_RUNTIME_UI_STANDARD_WINDOW_SCALE|
               RECOMP_RUNTIME_UI_STANDARD_AUDIO|RECOMP_RUNTIME_UI_STANDARD_VOLUME|
               RECOMP_RUNTIME_UI_STANDARD_RESUME;
    c.window_scale_max=6;
    c.extra_items=m.extras.data();
    c.extra_item_count=m.extras.size();
    m.ui=recomp_runtime_ui_create_standard(&c);
    if (m.ui) window.set_runtime_ui(m.ui);
}
#endif

int run(const GbaNetplayLaunch& launch,const GbaNetplayBoot& boot) {
    validate_gba_netplay_launch(launch);
    const auto checkpoint_path=launch.checkpoint_path.empty() ?
        boot.config_directory/"netplay"/("session-"+std::to_string(launch.session_id)+".paired") : launch.checkpoint_path;
    const auto checkpoint_absolute=std::filesystem::weakly_canonical(checkpoint_path);
    for (const auto& original:{boot.local_save,boot.rom_path,boot.bios_path})
        if (!original.empty() && checkpoint_absolute==std::filesystem::weakly_canonical(original))
            throw std::invalid_argument("paired checkpoint must not replace a cartridge save, ROM or BIOS");
    std::filesystem::create_directories(checkpoint_absolute.parent_path());
    // No BIOS image: a build without linked BIOS code boots each console natively.
    if (!boot.rom || (boot.bios && boot.bios->sha1_hex()!=gba::GbaBios::kExpectedSha1) ||
        gba::sha1(boot.rom->data(),boot.rom->size()).hex()!=boot.expected_rom_sha1)
        throw std::invalid_argument("netplay asset verification failed");
    if (!valid_save_size(boot.save.type,boot.save.size))
        throw std::invalid_argument("invalid netplay save hardware");
    const unsigned players=launch.player_count;
    GbaSessionConfig config;
    GbaLinkGroup link{launch.medium,{}};
    for (unsigned id=0;id<players;++id) {
        config.machines.push_back({id,launch.program_id,boot.expected_rom_sha1});
        link.machines.push_back(id); // machine ID == cable port
        config.input_machines.push_back(launch.seat_machine[id]);
    }
    config.links={std::move(link)};
    const auto session_config=config; // decodes the agreed owner save at the end
    GbaMultiplayerSession simulation(std::move(config));
    simulation.set_native_slices(true);
    for (unsigned id=0;id<players;++id) {
        auto& m=simulation.machine(id);
        m.ppu.set_rasterization_enabled(false);
        m.bus.set_bios(boot.bios); m.bus.set_rom(boot.rom->data(),boot.rom->size());
        if (!boot.bios) gba::bios_hle_native_boot(m.execution,m.bus,0x08000000u);
        configure_save(m.bus.save(),boot.save);
        if (launch.setup_instance) launch.setup_instance(m);
    }
    if (launch.resume_path.empty())
        load_owner_save(simulation.input_machine(launch.local_seat).bus.save(),boot.local_save);
    // Reject unsupported peripheral/enhancement state before opening transport.
    simulation.save_state();
    GbaNetplayMatchOptions options;
    options.network.local_slot=launch.local_seat;
    options.network.session_id=launch.session_id;
    options.network.input_delay=launch.input_delay;
    options.network.slot_count=static_cast<rnet_u8>(players);
    options.network.occupied_mask=(1u<<players)-1;
    options.prediction=launch.prediction; options.rollback=launch.rollback;
    options.force_turn=launch.force_turn;
    options.planned_finish_tick=boot.finish_tick;
    options.identity=std::string(launch.medium==GbaLinkMedium::Wireless ? "gba-wireless/1:" : "gba-cable/1:")+launch.program_id+":"+launch.build_identity+":"+
        boot.expected_rom_sha1+":"+(boot.bios ? boot.bios->sha1_hex() : std::string("no-bios"))+":"+
        std::to_string(static_cast<unsigned>(boot.save.type))+":"+std::to_string(boot.save.size)+":"+
        gba_netplay_seat_identity(launch)+(boot.bios ? ":native-lle" : ":native-hle");
    const auto identity_digest=gba::sha1(reinterpret_cast<const std::uint8_t*>(options.identity.data()),options.identity.size());
    options.build_fingerprint=std::uint32_t(identity_digest.bytes[0])|
        (std::uint32_t(identity_digest.bytes[1])<<8)|(std::uint32_t(identity_digest.bytes[2])<<16)|
        (std::uint32_t(identity_digest.bytes[3])<<24);
    if (!options.build_fingerprint) options.build_fingerprint=1;
    // Wall time is sampled only here; startup exchanges each owner's seed.
    options.rtc_seed_seconds=std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    if (!launch.resume_path.empty()) {
        GbaConfirmedCheckpoint saved;
        std::string error;
        if (!gba_load_checkpoint_archive(launch.resume_path,options.identity,saved,&error) ||
            !simulation.load_state(saved.state,&error)) throw std::runtime_error("cannot resume paired session: "+error);
        options.restored_pair=true;
    }
    std::unique_ptr<GbaNetplayPresentation> presentation;
    const bool adaptive = launch.view == GbaNetplayView::Adaptive;
    const unsigned initial_width = gba_netplay_view_width(launch.view, 0, 0,
                                                          launch.view_policy.max_width);
    presentation = std::make_unique<GbaNetplayPresentation>(launch.view_policy, boot.affine_filter, boot.internal_resolution);
    presentation->request_width(initial_width);
    simulation.input_machine(launch.local_seat).ppu.set_presentation_observer(presentation.get());
    struct DetachPresentation {
        GbaMultiplayerSession& simulation;
        unsigned seat;
        ~DetachPresentation() { simulation.input_machine(seat).ppu.set_presentation_observer(nullptr); }
    } detach{simulation, launch.local_seat};
    // This player's own cartridge save as the match starts it: the file on a cold start, this
    // console in the archive on a resume (startup re-applies the same bytes).
    const auto started_save=owner_save_bytes(simulation.input_machine(launch.local_seat).bus.save());
    GbaNetplayMatch match(simulation,std::move(options));
    const auto transport=gba_netplay_transport(launch);
    if (transport==GbaNetplayTransport::IceHub || transport==GbaNetplayTransport::IceGuest) {
        // Host relay over ICE: the waiting room already connected every link; the session
        // takes them over (nothing is renegotiated, no port is bound or dialled).
        if (!launch.ice) throw std::runtime_error("cannot open netplay transport: no ICE links");
        int r=-1;
        if (transport==GbaNetplayTransport::IceHub) {
            std::vector<RNetIceAdoptSeat> seats;
            for (const auto& s : launch.ice->seats) seats.push_back({s.slot,static_cast<RNetIceAgent*>(s.agent)});
            r=rnet_session_start_ice_hub_adopt(match.transport(),seats.data(),static_cast<int>(seats.size()));
        } else {
            r=rnet_session_adopt_ice_agent(match.transport(),static_cast<RNetIceAgent*>(launch.ice->guest_agent));
        }
        if (r) throw std::runtime_error("cannot open netplay transport: the ICE links are not connected");
        launch.ice->adopted=true;  // the session owns the agents now
    } else if ((transport==GbaNetplayTransport::Hub ?
            rnet_session_start_lan_hub(match.transport(),launch.bind_endpoint.c_str()) :
            rnet_session_start_lan(match.transport(),launch.bind_endpoint.c_str(),launch.peer_endpoint.c_str()))) {
        throw std::runtime_error("cannot open netplay transport");
    }
    HostWindow window;
    window.set_stretch(boot.stretch); // applied when the window opens
    if (!window.open(boot.scale,initial_width,160,boot.title.c_str(),boot.screen.c_str(),
            boot.linear_filter,boot.sharp_filter,adaptive,true,boot.audio_rate))
        throw std::runtime_error("cannot open netplay window");
    window.load_input_config(boot.config_directory.string().c_str(),false);
    if (launch.host_overlay) window.set_host_overlay(launch.host_overlay);
    window.set_fullscreen(boot.fullscreen); window.set_volume(boot.volume);
    window.set_fps_readout(boot.show_fps);
#if defined(GBARECOMP_RUNTIME_UI)
    OnlineMenu menu;  // after the window: it lets go of the window before the window closes
    open_online_menu(menu,window,boot);
    const auto menu_open=[&] { return menu.ui && recomp_runtime_ui_is_open(menu.ui); };
#else
    const auto menu_open=[] { return false; };
#endif
    std::uint16_t buttons=0;
    match.sample_local=[&](std::uint32_t) { return buttons; };
    GbaNetplayPacer pacer;
    GbaNetplayOutput output;
    // Connection quality while running: once a second the line under the FPS readout (F),
    // every 30 s a summary for the launcher's log. The margin is how many frames early the
    // other seats' inputs arrive (the session's remote lead, sampled every frame): above 0
    // the match runs smoothly, at 0 or below it waits or rolls back. The input transit is
    // what the delay does not cover: (delay - 1 - margin) frames. Rollback frames and freezes
    // (input stalls that ended) are counted too; quality: good, fair or poor.
    struct NetQuality {
        GbaNetplayPacer::Clock::time_point second, window;
        bool started = false;
        unsigned forwards = 0;
        std::uint64_t replay0 = 0;
        std::uint32_t stalls0 = 0;
        unsigned seconds = 0, rtt_n = 0, rtt_max = 0, wait_max = 0, poor = 0, fair = 0;
        double fps_sum = 0, fps_min = 1e9;
        std::uint64_t rtt_sum = 0, replay = 0;
        std::uint32_t stalls = 0;
        int delay = 0;
        long long lead_sum = 0; unsigned lead_n = 0; int lead_min = 1 << 20;     // this second
        long long w_lead_sum = 0; unsigned w_lead_n = 0; int w_lead_min = 1 << 20; // this window
        // KAMO: how many frames each seat's inputs trail the newest seat (network transit plus
        // a PC that cannot keep up; every PC runs at the pace of the slowest one).
        double behind_sum[4] = {}; unsigned behind_n = 0;
        // KAMO: what a frame costs this PC, in ms: running every console (sim), putting the
        // picture on screen (draw), and re-running frames after a wrong prediction (replay).
        // A PC whose sim + draw nears the 16.7 ms of a frame holds the whole room back.
        double sim_ms = 0, sim_max = 0, draw_ms = 0, draw_max = 0, replay_ms = 0;
        unsigned sim_n = 0, draw_n = 0;
        double sec_ms = 0; unsigned sec_n = 0;   // this second: sim + draw, and frames
    } net;
    // Test hooks (never set by the menu): GBA_NETPLAY_TEST_WORK_MS adds that much work to every
    // frame, a slow PC; GBA_NETPLAY_TEST_MASH=<frames> changes this seat's buttons every that
    // many frames, a player who never stops, for runs without a keyboard.
    const auto test_number=[](const char* name) { const char* v=std::getenv(name); return v ? std::atoi(v) : 0; };
    const int test_work_ms=std::clamp(test_number("GBA_NETPLAY_TEST_WORK_MS"),0,100);
    const int test_mash=std::clamp(test_number("GBA_NETPLAY_TEST_MASH"),0,600);
    std::uint64_t test_frames=0;
    const auto net_summary = [&](const char* when) {
        if (!net.seconds) return;
        char ping[48] = "n/a";
        if (net.rtt_n) std::snprintf(ping, sizeof(ping), "avg %u max %u ms", unsigned(net.rtt_sum / net.rtt_n), net.rtt_max);
        char line[360];
        std::snprintf(line, sizeof(line),
            "net %s %us: fps avg %.1f min %.1f | input margin avg %.1f min %d frames | ping %s "
            "| delay %d | rollback %llu frames (%.1f/s) | freezes %u (longest wait %u ms) | seconds fair %u poor %u",
            when, net.seconds, net.fps_sum / net.seconds, net.fps_min,
            net.w_lead_n ? double(net.w_lead_sum) / net.w_lead_n : 0.0, net.w_lead_n ? net.w_lead_min : 0,
            ping, net.delay,
            static_cast<unsigned long long>(net.replay), double(net.replay) / net.seconds,
            unsigned(net.stalls), net.wait_max, net.fair, net.poor);
        std::string text = line;
        if (net.behind_n) {
            const unsigned seats = std::min(launch.player_count, 4u);
            text += " | inputs behind (frames):";
            for (unsigned s = 0; s < seats; ++s) {
                char seat[32];
                std::snprintf(seat, sizeof(seat), " P%u %.1f%s", s + 1, net.behind_sum[s] / net.behind_n,
                              s == launch.local_seat ? " (you)" : "");
                text += seat;
            }
        }
        {
            char cost[160];
            std::snprintf(cost, sizeof(cost), " | this PC per frame: sim avg %.1f max %.1f ms, draw avg %.1f max %.1f ms"
                          " | rollback work %.0f ms",
                          net.sim_n ? net.sim_ms / net.sim_n : 0.0, net.sim_max,
                          net.draw_n ? net.draw_ms / net.draw_n : 0.0, net.draw_max, net.replay_ms);
            text += cost;
        }
        if (launch.log_line) launch.log_line(text);
        else std::fprintf(stderr, "seat %u %s\n", launch.local_seat, text.c_str());
        net.sim_ms = net.sim_max = net.draw_ms = net.draw_max = net.replay_ms = 0;
        net.sim_n = net.draw_n = 0;
        for (double& v : net.behind_sum) v = 0;
        net.behind_n = 0;
        net.seconds = net.rtt_n = net.rtt_max = net.wait_max = net.poor = net.fair = 0;
        net.fps_sum = 0; net.fps_min = 1e9; net.rtt_sum = net.replay = 0; net.stalls = 0;
        net.w_lead_sum = 0; net.w_lead_n = 0; net.w_lead_min = 1 << 20;
    };
    std::string previous_title;
    bool closing=false;
    bool waiting_logged=false;
    auto last_present=GbaNetplayPacer::Clock::now();
    // KAMO's menu sets KAMO_LANG=es, it, fr or de (the banners over the game); anything else is English.
    const int lang=[] { const char* l=std::getenv("KAMO_LANG");
        if (!l) return 0;
        if (l[0]=='e' && l[1]=='s') return 1;
        if (l[0]=='i' && l[1]=='t') return 2;
        if (l[0]=='f' && l[1]=='r') return 3;
        if (l[0]=='d' && l[1]=='e') return 4;
        return 0; }();
    const auto L=[lang](const char* es,const char* en,const char* it,const char* fr,const char* de) {
        const char* const texts[]={en,es,it,fr,de}; return std::string(texts[lang]); };
    const auto leave=[&](const char* how) {
        if (closing) return;
        closing=true; match.request_checkpoint();
        if (launch.log_line) launch.log_line(std::string("leaving (")+how+"): saving the match with every player");
    };
    std::string previous_alert;
    while (true) {
        if (launch.pump_lobby) launch.pump_lobby();
        const auto events=window.pump();
        if (events.terminating) return 0; // keep the previous durable pair
        // Esc opens the menu (it never leaves); closing the window saves and leaves.
        if (events.quit) {
            if (closing || match.phase()==GbaNetplayMatch::Phase::Starting) {
                if (launch.log_line) launch.log_line("window closed again: left without saving");
                return 0;
            }
            leave("window closed");
        }
#if defined(GBARECOMP_RUNTIME_UI)
        if (menu.leave) {
            menu.leave=false;
            if (match.phase()==GbaNetplayMatch::Phase::Starting) {
                if (launch.log_line) launch.log_line("left from the menu before the match started");
                return 0;
            }
            leave("menu");
        }
#endif
        if (events.save_slot && match.phase()==GbaNetplayMatch::Phase::Running) leave("save key");
        buttons=static_cast<std::uint16_t>(~events.keyinput&0x3ff);
        if (test_mash) {   // Right, Right+A, Left, B, nothing... each seat out of step
            static constexpr std::uint16_t pattern[]={0x010,0x011,0x020,0x002,0x000,0x041,0x080,0x001};
            buttons=pattern[(test_frames/unsigned(test_mash)+launch.local_seat*3)%std::size(pattern)];
        }
        if (events.toggle_fullscreen) window.set_fullscreen(window.fullscreen() ? 0 : 1);
        if (events.window_bigger) window.adjust_scale(1);
        if (events.window_smaller) window.adjust_scale(-1);
        if (events.volume_up) window.set_volume(window.volume()+5);
        if (events.volume_down) window.set_volume(window.volume()-5);
        if (events.toggle_fps) window.set_fps_readout(!window.fps_readout());
        if (adaptive && presentation) {
            int width=0, height=0;
            if (window.drawable_size(&width,&height))
                presentation->request_width(gba_netplay_view_width(launch.view,width,height,
                    launch.view_policy.max_width));
        }
        // Pause, turbo, rewind and single-machine load never reach this
        // simulation. A save hotkey requests a confirmed paired save-and-leave.
        const auto now=GbaNetplayPacer::Clock::now();
        const auto step=match.poll(pacer.ready(now));
        if (step!=GbaNetplayMatch::Step::Idle) {
            if (step==GbaNetplayMatch::Step::Forward && test_work_ms) {
                const auto until=GbaNetplayPacer::Clock::now()+std::chrono::milliseconds(test_work_ms);
                while (GbaNetplayPacer::Clock::now()<until) {}
            }
            const double ms=std::chrono::duration<double,std::milli>(GbaNetplayPacer::Clock::now()-now).count();
            if (step==GbaNetplayMatch::Step::Forward) {
                net.sim_ms+=ms; ++net.sim_n; net.sim_max=std::max(net.sim_max,ms); ++test_frames;
                net.sec_ms+=ms; ++net.sec_n;
            } else net.replay_ms+=ms;
        }
        if (step==GbaNetplayMatch::Step::Forward) {
            pacer.forwarded(now); ++net.forwards;
            if (net.started) {
                RNetSessionStats st{}; rnet_session_get_stats(match.transport(), &st);
                net.lead_sum += st.remote_lead; ++net.lead_n; net.lead_min = std::min(net.lead_min, st.remote_lead);
            }
        }
        if (match.phase()==GbaNetplayMatch::Phase::Running) {
            if (!net.started) {
                net.started = true; net.second = net.window = now; net.forwards = 0;
                net.replay0 = match.replay_ticks();
                RNetSessionStats st{}; rnet_session_get_stats(match.transport(), &st);
                net.stalls0 = st.stall_streaks;
            } else if (now - net.second >= std::chrono::seconds(1)) {
                const double secs = std::chrono::duration<double>(now - net.second).count();
                net.second = now;
                RNetSessionStats st{}; rnet_session_get_stats(match.transport(), &st);
                const unsigned rtt = match.rtt_estimate_ms();
                const auto replay = match.replay_ticks();
                const auto replayed = replay - net.replay0; net.replay0 = replay;
                const auto stalls = st.stall_streaks - net.stalls0; net.stalls0 = st.stall_streaks;
                const double fps = net.forwards / secs; net.forwards = 0;
                const bool have_lead = net.lead_n > 0;
                const double lead = have_lead ? double(net.lead_sum) / net.lead_n : 0.0;
                const int lead_min = have_lead ? net.lead_min : 0;
                net.w_lead_sum += net.lead_sum; net.w_lead_n += net.lead_n;
                if (have_lead) net.w_lead_min = std::min(net.w_lead_min, lead_min);
                net.lead_sum = 0; net.lead_n = 0; net.lead_min = 1 << 20;
                {   // KAMO: input tips per seat; this seat's own tip is its tick plus the delay.
                    const unsigned seats = std::min(launch.player_count, 4u);
                    long long tips[4] = {}; bool ok = true; long long newest = 0;
                    for (unsigned s = 0; s < seats && ok; ++s) {
                        if (s == launch.local_seat) { tips[s] = (long long)st.sim_tick + st.delay; }
                        else { rnet_u32 t = 0; ok = rnet_session_remote_tip(match.transport(), int(s), &t) != 0; tips[s] = t; }
                        newest = s ? std::max(newest, tips[s]) : tips[s];
                    }
                    if (ok) {
                        for (unsigned s = 0; s < seats; ++s) net.behind_sum[s] += double(newest - tips[s]);
                        ++net.behind_n;
                    }
                }
                const unsigned transit = unsigned(std::max(0.0, (int(st.delay) - 1 - lead) * 1000.0 / 59.7275));
                // KAMO: what a frame cost this PC in the last second. A frame lasts 16.7 ms: from
                // about 15 this PC is the one slowing the room down, whatever the connection.
                const double frame_ms = net.sec_n ? net.sec_ms / net.sec_n : 0.0;
                net.sec_ms = 0; net.sec_n = 0;
                const int quality = (rtt > 160 || stalls >= 2 || fps < 50 || frame_ms >= 16.0 || (have_lead && lead_min < 0)) ? 2 :
                                    (rtt > 80 || stalls >= 1 || replayed > 20 || fps < 57 || frame_ms >= 14.5 ||
                                     (have_lead && lead_min == 0)) ? 1 : 0;
                char text[144];
                if (rtt) std::snprintf(text, sizeof(text), "ping %u ms | delay %d | margin %d | rollback %llu/s | this PC %.0f ms%s",
                                       rtt, int(st.delay), lead_min, static_cast<unsigned long long>(replayed),
                                       frame_ms, frame_ms >= 15.0 ? " (slow)" : "");
                else std::snprintf(text, sizeof(text), "lag ~%u ms | delay %d | margin %d | rollback %llu/s | this PC %.0f ms%s",
                                   transit, int(st.delay), lead_min, static_cast<unsigned long long>(replayed),
                                   frame_ms, frame_ms >= 15.0 ? " (slow)" : "");
                window.set_net_readout(text, quality);
                net.delay = int(st.delay);   // the live value, for the summary
                ++net.seconds; net.fps_sum += fps; net.fps_min = std::min(net.fps_min, fps);
                if (rtt) { net.rtt_sum += rtt; ++net.rtt_n; net.rtt_max = std::max(net.rtt_max, rtt); }
                net.replay += replayed; net.stalls += stalls;
                net.wait_max = std::max(net.wait_max, unsigned(st.max_admit_wait_ms));
                if (quality == 2) ++net.poor; else if (quality == 1) ++net.fair;
                if (now - net.window >= std::chrono::seconds(30)) { net.window = now; net_summary("last"); }
            }
        }
        if (match.phase()==GbaNetplayMatch::Phase::Failed) {
            net_summary("final");
            if (launch.log_line) launch.log_line("match failed: "+match.error());
            throw std::runtime_error(match.error());
        }
        if (match.checkpoint_pending() && !boot.finish_tick) closing=true;
        if (match.phase()==GbaNetplayMatch::Phase::CheckpointReady) {
            net_summary("final");
            std::string error;
            if (!match.store_checkpoint(checkpoint_absolute,&error))
                throw std::runtime_error(error);
            std::printf("netplay agreed tick=%u bytes=%zu machine=%u\n",match.checkpoint().next_tick,
                match.checkpoint().state.size(),launch.seat_machine[launch.local_seat]);
            std::printf("netplay replay=%llu view=%u\n",static_cast<unsigned long long>(match.replay_ticks()),
                static_cast<unsigned>(launch.view));
            std::printf("netplay saved pair=%s\n",checkpoint_absolute.string().c_str());
            const auto until=GbaNetplayPacer::Clock::now()+std::chrono::seconds(1);
            while (GbaNetplayPacer::Clock::now()<until) {
                if (launch.pump_lobby) launch.pump_lobby();
                window.pump(); match.poll(false); pacer.idle();
            }
            if (launch.agreed_owner_save) {
                // Decoded into a scratch session, never read from the live one: with rollback
                // the live consoles may have run past the boundary on predicted input, and the
                // live session stays as the match left it. An empty `agreed` reports a failure.
                std::vector<std::uint8_t> agreed;
                try {
                    GbaMultiplayerSession scratch(session_config);
                    if (!scratch.load_state(match.checkpoint().state,&error)) throw std::runtime_error(error);
                    agreed=owner_save_bytes(scratch.input_machine(launch.local_seat).bus.save());
                } catch (const std::exception& e) {
                    const auto line=std::string("netplay agreed owner save not decoded: ")+e.what();
                    std::fprintf(stderr,"%s\n",line.c_str());
                    if (launch.log_line) launch.log_line(line);
                }
                launch.agreed_owner_save(boot.local_save,started_save,agreed);
            }
            return 0;
        }
        const auto connection=match.connection();
        const auto status=connection.phase==GbaConnectionPhase::Reconnecting ?
            "Reconnecting "+gba_netplay_seat_names(connection.seats)+" ("+std::to_string((connection.grace_remaining_ms+999)/1000)+"s)" :
            match.phase()==GbaNetplayMatch::Phase::Starting ? std::string("Connecting") :
            (closing || (match.checkpoint_pending() && !boot.finish_tick)) ?
                std::string("Saving and leaving - close again to discard") :
            "Online - Player "+std::to_string(launch.seat_machine[launch.local_seat]+1);
        const auto title=boot.title+" - "+status;
        if (title!=previous_title) {
            window.set_title(title.c_str()); previous_title=title;
            if (connection.phase==GbaConnectionPhase::Reconnecting) {
                if (launch.log_line && !waiting_logged) {
                    launch.log_line("waiting for "+gba_netplay_seat_names(connection.seats)+" (no input received)");
                    waiting_logged=true;
                }
            } else {
                if (waiting_logged && connection.phase==GbaConnectionPhase::Connected && launch.log_line)
                    launch.log_line("every player is answering again");
                waiting_logged=false;
            }
        }
        {   // The same news over the game: the title bar is hidden in fullscreen.
            std::string alert;
            if (connection.phase==GbaConnectionPhase::Reconnecting) {
                std::string who=gba_netplay_seat_names(connection.seats);
                if (lang) {
                    const std::string player=L("jugador ","","giocatore ","joueur ","Spieler ");
                    for (auto at=who.find("player ");at!=std::string::npos;at=who.find("player ",at+player.size()))
                        who.replace(at,7,player);
                }
                alert=L("Esperando al ","Waiting for ","In attesa di ","En attente : ","Warte auf ")+who+" - "+std::to_string((connection.grace_remaining_ms+999)/1000)+" s";
            } else if (closing || (match.checkpoint_pending() && !boot.finish_tick)) {
                alert=L("Guardando la partida...","Saving the match...","Salvataggio della partita...",
                        "Sauvegarde de la partie...","Die Partie wird gespeichert...");
            }
            if (alert!=previous_alert) { window.set_alert(alert.c_str()); previous_alert=alert; }
        }
        // While the match waits no frame arrives to carry a banner or the menu: show the last one again.
        if ((connection.phase==GbaConnectionPhase::Reconnecting || closing || menu_open()) &&
            now-last_present>=std::chrono::milliseconds(250)) {
            if (const auto* pixels=presentation->pixels()) {
                window.present(pixels,presentation->width(),presentation->height());
                last_present=now;
            }
        }
        if (match.take_output(output)) {
            last_present=now;
            const auto draw_start=GbaNetplayPacer::Clock::now();
            // Canonical consoles keep no raster. After a mid-frame restore,
            // wait for a complete private presentation, while audio advances.
            if (launch.before_present) launch.before_present(simulation.input_machine(launch.local_seat));
            if (const auto* pixels=presentation->pixels()) {
                const unsigned width=presentation->logical_width();
                if (!window.set_surface_size(width,160))
                    throw std::runtime_error("cannot resize netplay presentation surface");
                window.set_view_margins((width-240)/2,(width-240)-(width-240)/2,0,0);
                window.present(pixels,presentation->width(),presentation->height());
            }
            {
                const double ms=std::chrono::duration<double,std::milli>(GbaNetplayPacer::Clock::now()-draw_start).count();
                net.draw_ms+=ms; ++net.draw_n; net.draw_max=std::max(net.draw_max,ms); net.sec_ms+=ms;
            }
            std::size_t offset=0;
            for (const auto& block:output.audio_blocks) {
                window.push_audio_block(output.audio.data()+offset,block.count,block.rate);
                offset+=block.count;
            }
        }
        if (step==GbaNetplayMatch::Step::Idle) pacer.idle();
    }
}
}
std::shared_ptr<GbaNetplayLaunch> make_gba_netplay_launch(std::string program,std::string build,
    std::string content,void (*setup)(GbaInstance&)) {
    auto launch=std::make_shared<GbaNetplayLaunch>();
    launch->program_id=std::move(program); launch->build_identity=std::move(build);
    launch->content_sha256=std::move(content); launch->setup_instance=setup; launch->run=run;
    return launch;
}
}
