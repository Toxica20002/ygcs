# ##############################################################################
# ygcs-cli client target
# ##############################################################################

add_executable(ygcs-cli
    main.cc
    http/http_client.cc
    commands/commands.cc
    tui/tui_state.cc
    tui/tui.cc
)

target_include_directories(ygcs-cli
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(ygcs-cli PRIVATE cxx_std_17)

target_link_libraries(ygcs-cli
    PRIVATE
        jsoncpp_lib
        ftxui::screen
        ftxui::dom
        ftxui::component
)
