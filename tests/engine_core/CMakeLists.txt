target_sources(gw_tests PRIVATE
    test_Entity.cpp
    test_HierarchyManager.cpp
    test_transform_systems.cpp
    test_ComponentPool.cpp
    test_ComponentPoolSparse.cpp
    test_World.cpp
    test_WorldEntities.cpp
    test_Reflection.cpp
    test_SystemRegistry.cpp
    test_GameLoop.cpp
    input/test_KeyChord.cpp
    input/test_InputActionMap.cpp
    input/test_InputContextStack.cpp
    input/test_InputState.cpp
    scene/test_SceneBinary.cpp
    scene/test_SceneJson.cpp
)

target_include_directories(gw_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
