target_sources(gw_tests PRIVATE
    cli/test_Cli.cpp
    cli/test_ProjectScaffold.cpp
    model/test_EntityListModel.cpp
    model/test_InspectorModel.cpp
    panels/test_EntityListPanel.cpp
    panels/test_PropertiesPanel.cpp
    panels/test_FolderPanel.cpp
    panels/test_ViewportPanel.cpp
    panels/test_ConsolePanel.cpp
)

target_link_libraries(gw_tests PRIVATE gw_editor_cli)
