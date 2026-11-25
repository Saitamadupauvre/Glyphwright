engine_add_game(gw_test_game OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/game")
set_target_properties(gw_test_game PROPERTIES OUTPUT_NAME gw_test_game_logic)

target_compile_definitions(gw_tests PRIVATE
    GW_TEST_GAME_MODULE_PATH="$<TARGET_FILE:gw_test_game>"
)
