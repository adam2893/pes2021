// pes_host: the command line. Every mode but the last runs in a terminal; the window is behind window.h (sdl/window.cpp, or no_window.cpp in a
// build without SDL3).
// Milestone 4: --data <dir> --show <vfs path> mounts the CPKs, reads an ftex through the VFS and shows it. --frames N exits after N presented
// frames and --snapshot <bmp> writes the last one, so that the window can be checked without a person.
#ifdef PES_WINDOW
#include <SDL3/SDL_main.h>  // iOS and Windows: SDL provides the program's entry
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>

#include "career_cli.h"
#include "construct_cli.h"
#include "formats/ftex/ftex.h"
#include "group_cli.h"
#include "match_cli.h"
#include "menu_cli.h"
#include "ml_cli.h"
#include "match_demonstration.h"
#include "mods_report.h"
#include "practice_view.h"
#include "scene_view.h"
#include "season_cli.h"
#include "vfs/vfs.h"
#include "window.h"

int main(int argc, char** argv) {
    long max_frames = -1;
    const char *data_dir = nullptr, *show = nullptr, *snap_path = nullptr, *season = nullptr, *keys = nullptr, *groups = nullptr, *records = nullptr, *knockouts = nullptr, *continental = nullptr, *kick = nullptr, *control = nullptr, *start = nullptr, *record = nullptr, *saves = nullptr, *script = nullptr, *language = nullptr;
    const char *mods = nullptr, *clip = nullptr, *ground = nullptr;
    int camera = 0;
    bool career = false, practice = false, menu = false, check_mods = false, player = false, original = false, unfinished = false;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--frames") == 0) max_frames = std::strtol(argv[i + 1], nullptr, 10);
        if (std::strcmp(argv[i], "--data") == 0) data_dir = argv[i + 1];
        if (std::strcmp(argv[i], "--show") == 0) show = argv[i + 1];
        if (std::strcmp(argv[i], "--snapshot") == 0) snap_path = argv[i + 1];
        if (std::strcmp(argv[i], "--season") == 0) season = argv[i + 1];
        if (std::strcmp(argv[i], "--keys") == 0) keys = argv[i + 1];
        if (std::strcmp(argv[i], "--groups") == 0) groups = argv[i + 1];
        if (std::strcmp(argv[i], "--records") == 0) records = argv[i + 1];
        if (std::strcmp(argv[i], "--knockouts") == 0) knockouts = argv[i + 1];
        if (std::strcmp(argv[i], "--continental") == 0) continental = argv[i + 1];
        if (std::strcmp(argv[i], "--kick") == 0) kick = argv[i + 1];
        if (std::strcmp(argv[i], "--control") == 0) control = argv[i + 1];
        if (std::strcmp(argv[i], "--start") == 0) start = argv[i + 1];
        if (std::strcmp(argv[i], "--record") == 0) record = argv[i + 1];
        if (std::strcmp(argv[i], "--saves") == 0) saves = argv[i + 1];
        if (std::strcmp(argv[i], "--script") == 0) script = argv[i + 1];
        if (std::strcmp(argv[i], "--language") == 0) language = argv[i + 1];
        if (std::strcmp(argv[i], "--mods") == 0) mods = argv[i + 1];
        if (std::strcmp(argv[i], "--ground") == 0) ground = argv[i + 1];
        if (std::strcmp(argv[i], "--clip") == 0) clip = argv[i + 1];
        if (std::strcmp(argv[i], "--camera") == 0) camera = std::atoi(argv[i + 1]);
    }
    for (int i = 1; i < argc; ++i) {
        career = career || std::strcmp(argv[i], "--career") == 0;
        practice = practice || std::strcmp(argv[i], "--practice") == 0;
        original = original || std::strcmp(argv[i], "--3d") == 0;
        player = player || std::strcmp(argv[i], "--player") == 0;
        menu = menu || std::strcmp(argv[i], "--menu") == 0;
        unfinished = unfinished || std::strcmp(argv[i], "--unfinished-match") == 0;  // with --menu: matches outside a career open the match engine's demonstration (PH-G10)
        check_mods = check_mods || std::strcmp(argv[i], "--check-mods") == 0;
    }
    // The user's mods lie in the folder "mods" beside the careers, or where --mods says (docs/modding.md). The checks against captures never see them.
    const auto mods_folder = [&](const std::string& own) { return mods ? std::string(mods) : own.empty() ? std::string() : own + "/mods"; };
    if (check_mods) {  // no window: --data <dir> --check-mods [--mods <dir> | --saves <dir>] [--language <folder>]
        if (!data_dir) {
            std::fprintf(stderr, "--check-mods needs --data <dir>, the Data folder of the installed game\n");
            return 2;
        }
        return pes::platform::check_mods(data_dir, mods_folder(saves ? saves : mods ? "" : pes::platform::own_folder("career")), language ? language : "eng");
    }
    if (menu) {  // the original's main menu in a window: --data <dir> --menu [--saves <dir>] [--language <folder>]; for checks --frames <n> and --snapshot <bmp>
        if (!data_dir) {
            std::fprintf(stderr, "--menu needs --data <dir>, the Data folder of the installed game\n");
            return 2;
        }
        const std::string own = saves ? saves : pes::platform::own_folder("career");
        if (own.empty()) {
            std::fprintf(stderr, "no folder for the saves; name one with --saves <dir>\n");
            return 1;
        }
        pes::platform::MenuProgram program{data_dir, own, language ? language : "", max_frames, snap_path ? snap_path : "", mods_folder(own)};
        if (unfinished) program.show_match = [mods = program.mods_dir](pes::platform::Pages& pages, const pes::platform::CareerSession& session, std::shared_ptr<const pes::match::Setup> setup, uint32_t now) {
            pes::platform::open_demonstration(pages, session, mods, std::move(setup), now);
        };
        return pes::platform::run_menu(program);
    }
    if (career) {  // a career in the terminal (docs/career-program.md): no window
        if (!data_dir) {
            std::fprintf(stderr, "--career needs --data <dir>, the Data folder of the installed game\n");
            return 2;
        }
        pes::platform::CareerProgram p;
        p.data_dir = data_dir;
        if (saves) p.saves_dir = saves;
        if (script) p.script = script;
        if (language) p.language = language;
        for (int i = 1; i < argc; ++i) {
            if (std::strcmp(argv[i], "--plain") == 0) p.editing = false;
            if (std::strcmp(argv[i], "--no-log") == 0) p.log = false;
        }
        if (!saves) {  // the place the system gives a program for its files
            p.saves_dir = pes::platform::own_folder("career");
            if (p.saves_dir.empty()) {
                std::fprintf(stderr, "no folder for the saves; name one with --saves <dir>\n");
                return 1;
            }
        }
        p.mods_dir = mods_folder(p.saves_dir);
        return pes::platform::run_career(p);
    }
    for (int i = 1; i + 2 < argc; ++i)
        if (std::strcmp(argv[i], "--construct") == 0) {  // headless: --data <dir> --construct <base dump> <club id> (hybrid World, K5w)
            if (!data_dir) {
                std::fprintf(stderr, "--construct needs --data <dir>\n");
                return 2;
            }
            return pes::platform::run_construct(data_dir, argv[i + 1], uint32_t(std::strtoul(argv[i + 2], nullptr, 10)), 1);
        }
    for (int i = 1; i + 2 < argc; ++i)
        if (std::strcmp(argv[i], "--ml-days") == 0) {  // headless: --data <dir> --ml-days <dump> <n>
            if (!data_dir) {
                std::fprintf(stderr, "--ml-days needs --data <dir>\n");
                return 2;
            }
            return pes::platform::run_ml_days(data_dir, argv[i + 1], int(std::strtol(argv[i + 2], nullptr, 10)));
        }
    if (season) {  // no window
        if (!data_dir) {
            std::fprintf(stderr, "--season needs --data <dir>\n");
            return 2;
        }
        return pes::platform::run_season(data_dir, season, keys ? keys : "");
    }
    if (practice) {  // --data <dir> --practice [--start <control file>] [--record <control file>] [--3d [--mods <folder>] [--ground <st002[:night][:rain]>]]; with --frames <n> no window, optional --snapshot <bmp>
        if (!data_dir) {
            std::fprintf(stderr, "--practice needs --data <dir>\n");
            return 2;
        }
        return pes::platform::run_practice(data_dir, {start ? start : "", record ? record : "", snap_path ? snap_path : "", original, mods ? mods : "", ground ? ground : "st002", max_frames});
    }
    if (player) {  // an original player on an original pitch: --data <dir> --player [--clip <name>] [--camera <0 to 3>] [--ground <stadium>] [--mods <dir>]; with --frames <n> no window, optional --snapshot <bmp>
        if (!data_dir) {
            std::fprintf(stderr, "--player needs --data <dir>, the Data folder of the installed game\n");
            return 2;
        }
        return pes::platform::run_player_view(data_dir, {mods ? mods : "", clip ? clip : "", ground ? ground : "st048", snap_path ? snap_path : "", camera, max_frames});
    }
    if (kick || control) {  // no window
        if (!data_dir) {
            std::fprintf(stderr, "%s needs --data <dir>\n", kick ? "--kick" : "--control");
            return 2;
        }
        return kick ? pes::platform::run_kick(data_dir, kick) : pes::platform::run_control(data_dir, control);
    }
    if (continental) {  // no window
        if (!data_dir) {
            std::fprintf(stderr, "--continental needs --data <dir> (optional --records <club_ranking fixture>)\n");
            return 2;
        }
        return pes::platform::run_continental(data_dir, continental, records ? records : "");
    }
    if (knockouts) {  // no window
        if (!data_dir) {
            std::fprintf(stderr, "--knockouts needs --data <dir>\n");
            return 2;
        }
        return pes::platform::run_knockouts(data_dir, knockouts);
    }
    if (groups) {  // no window
        if (!data_dir) {
            std::fprintf(stderr, "--groups needs --data <dir> (optional --records <club_ranking fixture>)\n");
            return 2;
        }
        return pes::platform::run_groups(data_dir, groups, records ? records : "");
    }
    if (show && !data_dir) {
        std::fprintf(stderr, "--show needs --data <dir>\n");
        return 2;
    }
    pes::ftex::Texture tex;
    if (data_dir) {
        try {
            pes::vfs::Vfs vfs;
            vfs.mount_game(data_dir);
            std::printf("vfs: %zu archives, %zu files, %zu duplicate paths overridden, %zu failed\n", vfs.archive_count(),
                        vfs.file_count(), vfs.duplicate_count(), vfs.failed().size());
            for (const auto& f : vfs.failed()) std::printf("  failed: %s\n", f.c_str());
            if (show) {
                const auto bytes = vfs.read(show);
                tex = pes::ftex::parse(bytes.data(), bytes.size());
                std::printf("ftex %s: %ux%u, %u mips, from %s\n", show, tex.width, tex.height, tex.mip_count,
                            vfs.source(show).c_str());
                if (tex.cube || tex.depth != 1 || tex.mips.empty()) throw std::runtime_error("not a plain 2D texture");
            }
        } catch (const std::exception& e) {
            std::fprintf(stderr, "load failed: %s\n", e.what());
            return 1;
        }
    }
    return pes::platform::open_window({show ? &tex : nullptr, max_frames, snap_path});
}
