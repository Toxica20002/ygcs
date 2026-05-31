#include "../commands/commands.h"
#include "../utils/url_utils.h"
#include "../utils/json_utils.h"
#include "../http/http_client.h"
#include "tui_state.h"

#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/screen.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/component/event.hpp>

#include <iostream>
#include <string>
#include <vector>
#include <filesystem>

namespace fs = std::filesystem;

namespace cli
{

    // ─────────────────────────────────────────────────────────────────────────────
    // runTui
    // ─────────────────────────────────────────────────────────────────────────────

    int runTui(const Config &c)
    {
        using namespace ftxui;

        TuiState state;
        state.config = c;
        state.hostInput = c.host;
        state.portInput = std::to_string(c.port);
        state.projectInput = c.project;

        // Initial check and fetch
        state.checkHealth();
        if (state.isHealthy)
        {
            state.refreshBuckets();
        }
        else
        {
            state.statusMsg = "✗ Ready (Server Offline)";
            state.isErrorStatus = true;
        }

        auto screen = ScreenInteractive::TerminalOutput();

        // ── Left Sidebar Navigation ──
        auto tab_selection = Menu(&state.tabNames, &state.selectedTab);

        // ── Tab 1: Buckets ──
        auto bucket_names_menu = Menu(&state.bucketDisplayNames, &state.selectedBucketIdx);
        auto new_bucket_input = Input(&state.newBucketInput, "new-bucket-name");

        auto select_bucket_btn = Button("Explore Objects", [&]()
                                        { state.exploreSelectedBucket(); });
        auto delete_bucket_btn = Button("Delete Bucket", [&]()
                                        { state.deleteSelectedBucket(); });
        auto refresh_buckets_btn = Button("Refresh Buckets", [&]()
                                          { state.refreshBuckets(); });
        auto clear_buckets_btn = Button("Clear All Buckets", [&]()
                                        { state.clearAllBuckets(); });
        auto create_bucket_btn = Button("Create Bucket", [&]()
                                        { state.createBucket(); });

        auto buckets_tab_container = Container::Vertical({bucket_names_menu,
                                                          Container::Horizontal({select_bucket_btn,
                                                                                 delete_bucket_btn,
                                                                                 refresh_buckets_btn,
                                                                                 clear_buckets_btn}),
                                                          Container::Horizontal({new_bucket_input,
                                                                                 create_bucket_btn})});

        auto buckets_tab_renderer = Renderer(buckets_tab_container, [&]()
                                             {
        Element list_element;
        if (state.bucketNames.empty()) {
            list_element = text("(No buckets found on GCS emulator)") | dim | center;
        } else {
            list_element = bucket_names_menu->Render() | vscroll_indicator | frame | size(HEIGHT, GREATER_THAN, 1);
        }

        return vbox({
            text(" 🪣   GCS STORAGE BUCKETS ") | bold | color(Color::Yellow) | center,
            separator(),
            list_element | border | flex,
            separator(),
            hbox({
                filler(),
                select_bucket_btn->Render(),
                text("  "),
                delete_bucket_btn->Render(),
                text("  "),
                refresh_buckets_btn->Render(),
                text("  "),
                clear_buckets_btn->Render(),
                filler()
            }),
            separator(),
            vbox({
                text(" ➕  Create New Bucket ") | bold | color(Color::Cyan),
                hbox({
                    text("  Name: "),
                    new_bucket_input->Render() | border | size(WIDTH, EQUAL, 35),
                    create_bucket_btn->Render()
                }) | center
            }) | border
        }); });

        // ── Tab 2: Objects ──
        auto object_menu = Menu(&state.objectDisplayNames, &state.selectedObjectIdx);
        auto prefix_input = Input(&state.prefixInput, "prefix/");
        auto upload_local_input = Input(&state.uploadLocalPathInput, "./local-file.txt");
        auto upload_dest_input = Input(&state.uploadDestPathInput, "remote-path.txt");
        auto download_dir_input = Input(&state.downloadOutputDirInput, ".");
        auto create_folder_input = Input(&state.newFolderNameInput, "folder-name");

        auto refresh_objects_btn = Button("Refresh", [&]()
                                          { state.refreshObjects(); });
        auto delete_obj_btn = Button("Delete Selected", [&]()
                                     { state.deleteSelectedObject(); });
        auto download_btn = Button("Download", [&]()
                                   { state.downloadSelectedObject(); });
        auto upload_btn = Button("Upload File", [&]()
                                 { state.uploadObject(); });
        auto create_folder_btn = Button("Create Folder", [&]()
                                        { state.createFolder(); });

        auto objects_tab_container = Container::Vertical({Container::Horizontal({prefix_input,
                                                                                 refresh_objects_btn}),
                                                          object_menu,
                                                          Container::Horizontal({Container::Vertical({delete_obj_btn,
                                                                                                      upload_local_input,
                                                                                                      upload_dest_input,
                                                                                                      upload_btn}),
                                                                                 Container::Vertical({download_dir_input,
                                                                                                      download_btn,
                                                                                                      create_folder_input,
                                                                                                      create_folder_btn})})});

        auto objects_tab_renderer = Renderer(objects_tab_container, [&]()
                                             {
        if (state.currentBucketName.empty()) {
            return vbox({
                text(" GCS Object Explorer ") | bold | color(Color::Cyan),
                separator(),
                vbox({
                    text("No active bucket selected!") | bold | color(Color::Yellow) | center,
                    text("Please go to 'Buckets' tab, select or create a bucket,") | dim | center,
                    text("then click 'Explore Objects' to view contents.") | dim | center
                }) | border | flex
            });
        }

        Element list_element;
        if (state.objects.empty()) {
            list_element = text("(No objects or folders found in bucket: '" + state.currentBucketName + "')") | dim | center;
        } else {
            auto table_header = vbox({
                hbox({
                    text("   Name") | bold | size(WIDTH, EQUAL, 42),
                    text("│ ") | dim,
                    text("Size") | bold | size(WIDTH, EQUAL, 12),
                    text("│ ") | dim,
                    text("Last Modified") | bold
                }) | size(HEIGHT, EQUAL, 1),
                separator()
            });
            
            list_element = vbox({
                table_header,
                object_menu->Render() | vscroll_indicator | frame | size(HEIGHT, GREATER_THAN, 1)
            });
        }

        return vbox({
            hbox({
                text(" 📂   EXPLORER: ") | bold | color(Color::Cyan),
                text(state.currentBucketName) | bold | color(Color::Yellow),
                filler(),
                text("Prefix: "),
                prefix_input->Render() | border | size(WIDTH, EQUAL, 16),
                refresh_objects_btn->Render()
            }),
            separator(),
            list_element | flex,
            separator(),
            hbox({
                vbox({
                    text(" File Actions ") | bold | color(Color::Cyan),
                    separator(),
                    delete_obj_btn->Render(),
                    filler(),
                    hbox({
                        text("Local Path:  "),
                        upload_local_input->Render() | border | size(WIDTH, EQUAL, 20)
                    }),
                    hbox({
                        text("Remote Name: "),
                        upload_dest_input->Render() | border | size(WIDTH, EQUAL, 20)
                    }),
                    upload_btn->Render()
                }) | border | flex,
                text("  "),
                vbox({
                    text(" Transfer / Create ") | bold | color(Color::Cyan),
                    separator(),
                    hbox({
                        text("Save Dir:    "),
                        download_dir_input->Render() | border | size(WIDTH, EQUAL, 20)
                    }),
                    download_btn->Render(),
                    filler(),
                    hbox({
                        text("New Folder:  "),
                        create_folder_input->Render() | border | size(WIDTH, EQUAL, 20)
                    }),
                    create_folder_btn->Render()
                }) | border | flex
            }) | size(HEIGHT, EQUAL, 11)
        }); });

        // ── Tab 3: Config ──
        auto host_input = Input(&state.hostInput, "localhost");
        auto port_input = Input(&state.portInput, "4443");
        auto project_input = Input(&state.projectInput, "local-emulator");

        auto apply_config_btn = Button("Apply Config & Recheck", [&]()
                                       { state.applyConfig(); });

        auto config_tab_container = Container::Vertical({host_input,
                                                         port_input,
                                                         project_input,
                                                         apply_config_btn});

        auto config_tab_renderer = Renderer(config_tab_container, [&]()
                                            {
        auto health_color = state.isHealthy ? color(Color::Green) : color(Color::Red);
        auto health_icon = state.isHealthy ? text("  ✔  ") | bold | color(Color::Green) : text("  ✘  ") | bold | color(Color::Red);
        
        return vbox({
            text(" ⚙️   GCS EMULATOR SERVER CONFIGURATION ") | bold | color(Color::Green) | center,
            separator(),
            vbox({
                hbox({ text("  Server Host:  ") | bold, host_input->Render() | border | size(WIDTH, EQUAL, 35) }) | center,
                hbox({ text("  Server Port:  ") | bold, port_input->Render() | border | size(WIDTH, EQUAL, 35) }) | center,
                hbox({ text("  Project ID:   ") | bold, project_input->Render() | border | size(WIDTH, EQUAL, 35) }) | center
            }) | size(WIDTH, EQUAL, 65) | center,
            vbox({
                text(" Connection Status ") | bold,
                separator(),
                hbox({ text("Status:          "), text(state.serverHealth) | bold | health_color, health_icon }),
                hbox({ text("Endpoints Base:  "), text("http://" + state.config.host + ":" + std::to_string(state.config.port)) | dim })
            }) | border | size(WIDTH, EQUAL, 65) | center,
            filler(),
            hbox({
                filler(),
                apply_config_btn->Render(),
                filler()
            })
        }); });

        // ── Tab 4: Help ──
        auto help_tab_container = Container::Vertical({});
        auto help_tab_renderer = Renderer(help_tab_container, [&]()
                                          { return vbox({text(" ❓   YELLOW GCS TUI HELP & USER GUIDE ") | bold | color(Color::Magenta) | center,
                                                         separator(),
                                                         vbox({text(" Key Controls ") | bold | color(Color::Yellow),
                                                               separator(),
                                                               hbox({text("  [Tab]       ") | bold | color(Color::Cyan), text(" Move focus to next input, button, or menu item")}),
                                                               hbox({text("  [Shift+Tab] ") | bold | color(Color::Cyan), text(" Move focus to previous interactive item")}),
                                                               hbox({text("  [Up/Down]   ") | bold | color(Color::Cyan), text(" Scroll / navigate list items in active menus")}),
                                                               hbox({text("  [Enter]     ") | bold | color(Color::Cyan), text(" Trigger button actions or select item")}),
                                                               hbox({text("  [Escape]    ") | bold | color(Color::Cyan), text(" Safely exit/quit the TUI application")})}) |
                                                             border,
                                                         separator(),
                                                         vbox({text(" GCS Virtual Storage Concepts ") | bold | color(Color::Yellow),
                                                               separator(),
                                                               text("  • Buckets: Isolated containers for simulated storage. Created via API."),
                                                               text("  • Objects: Simulated file items containing data, metadata, and virtual directories."),
                                                               text("  • Virtual Directories: Folders are represented by trailing slashes '/' in object names.")}) |
                                                             border,
                                                         separator(),
                                                         vbox({text(" About implementation ") | bold | color(Color::Blue),
                                                               hbox({text("  • Engine:   "), text("ArthurSonzogni/FTXUI library in C++") | dim}),
                                                               hbox({text("  • Backend:  "), text("ygcs Drogon-based Google Cloud Storage emulator backend") | dim})}) |
                                                             border,
                                                         filler()}); });

        // ── Core Layout Container Assembly ──
        auto tab_contents_container = Container::Tab({buckets_tab_renderer,
                                                      objects_tab_renderer,
                                                      config_tab_renderer,
                                                      help_tab_renderer},
                                                     &state.selectedTab);

        auto global_container = Container::Horizontal({tab_selection,
                                                       tab_contents_container});

        // ── Main UI Renderer ──
        auto main_renderer = Renderer(global_container, [&]()
                                      {
        // Left Column (Sidebar)
        auto left_panel = vbox({
            text("  YGCS CLIENT ") | bold | color(Color::Yellow),
            text("  terminal ui ") | dim,
            separator(),
            tab_selection->Render() | size(HEIGHT, EQUAL, 8),
            filler(),
            text(" ygcs v1.0 ") | dim,
            text(" Press [Esc] to Exit ") | dim
        }) | border;

        // Right Column (Main Tab Display)
        Element right_panel;
        if (state.selectedTab == 0) {
            right_panel = buckets_tab_renderer->Render();
        } else if (state.selectedTab == 1) {
            right_panel = objects_tab_renderer->Render();
        } else if (state.selectedTab == 2) {
            right_panel = config_tab_renderer->Render();
        } else {
            right_panel = help_tab_renderer->Render();
        }

        // Bottom Banner (Status Information)
        auto status_color = state.isErrorStatus ? color(Color::Red) : color(Color::Green);
        auto status_bar = hbox({
            text(" STATUS: ") | bold,
            text(state.statusMsg) | status_color,
            filler()
        }) | border;

        return vbox({
            hbox({
                left_panel | size(WIDTH, EQUAL, 24),
                right_panel | flex
            }) | flex,
            status_bar
        }); });

        // Close on Escape or Ctrl+C
        auto main_renderer_with_event = CatchEvent(main_renderer, [&](Event event)
                                                   {
        if (event == Event::Escape) {
            screen.ExitLoopClosure()();
            return true;
        }
        return false; });

        screen.Loop(main_renderer_with_event);
        return 0;
    }

} // namespace cli
