cmake_minimum_required(VERSION 3.25)

project(OpenGL3D)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(glfw3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)


add_executable(OpenGL3D
    src/main.cpp
    src/CrashHandler.h
    src/CrashHandler.cpp
    src/ThirdPersonCamera.h
    src/ThirdPersonController.h

    src/noir/World.h
    src/noir/MeshBuilder.h
    src/noir/MeshBuilder.cpp
    src/noir/Models.h
    src/noir/Models.cpp
    src/noir/Train.h
    src/noir/Train.cpp
    src/noir/Scenery.h
    src/noir/Scenery.cpp
    src/noir/Character.h
    src/noir/Character.cpp
    src/noir/Brains.h
    src/noir/Brains.cpp
    src/noir/Combat.h
    src/noir/Combat.cpp
    src/noir/Effects.h
    src/noir/Effects.cpp
    src/noir/Ragdoll.h
    src/noir/Ragdoll.cpp
    src/noir/Animation.h
    src/noir/Animation.cpp
    src/noir/Freight.h
    src/noir/Freight.cpp
    src/noir/NoirGame.h
    src/noir/NoirGame.cpp

    Render/GPU/Texture.h
    Render/GPU/Texture.cpp
    Render/GPU/ShadowMap.h
    Render/GPU/ShadowMap.cpp
    Render/GPU/Buffer.h
    Render/GPU/Buffer.cpp
    Render/GPU/shaderClass.h
    Render/GPU/ShaderClass.cpp
    Render/Model.h
    Render/Renderer.h
    Render/Material.h
    Render/Model.cpp
    Render/Renderer.cpp
    Render/stb.cpp
    Render/DebugRender.h 
    Render/DebugRender.cpp
    Render/Frustum.h
    Render/Frustum.cpp
    Render/UIRenderer.h
    Render/UIRenderer.cpp
    Render/Particles.h
    Render/Particles.cpp

    Core/Engine.cpp
    Core/Input.cpp
    Core/Time.cpp
    Core/Window.cpp
    Core/AssetManager.h
    Core/AssetManager.cpp
    Core/Handlers.h
    Core/ShaderManager.h
    Core/ShaderManager.cpp
    Core/Scene.cpp
    Core/Scene.h
    Core/SceneSerializer.h
    Core/SceneSerializer.cpp

    Components/Camera.cpp
    Components/Camera.h
    Components/GameObject.h
    Components/GameObject.cpp
    Components/Lights.h
    Components/Lights.cpp

    Physics/RigidBody.h
    Physics/RigidBody.cpp
    Physics/PhysicsWorld.h
    Physics/PhysicsWorld.cpp
    Physics/Collider.h
    Physics/Collider.cpp
    Physics/Shape.h
    Physics/Shape.cpp

    Events/EventBus.cpp
    Events/EventBus.h
    Events/Events.h
    )
target_include_directories(OpenGL3D PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${Stb_INCLUDE_DIR}
)

target_link_libraries(OpenGL3D PRIVATE
    glfw
    glad::glad
    glm::glm
)

add_custom_command(TARGET OpenGL3D POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:OpenGL3D>/assets
)

if (WIN32)
    target_link_libraries(OpenGL3D PRIVATE dbghelp)
endif()

#release builds keep a .pdb too, so crash traces (src/CrashHandler.cpp) have names and lines
if (MSVC)
    target_compile_options(OpenGL3D PRIVATE $<$<CONFIG:Release>:/Zi>)
    target_link_options(OpenGL3D PRIVATE $<$<CONFIG:Release>:/DEBUG /OPT:REF /OPT:ICF>)
endif()

#debug builds: keep them playable. checked iterators off (every linked library is C or header-only, so the
#STL ABI can't mismatch) and light inlining (glm's tiny functions), stepping through code still works
if (MSVC)
    target_compile_definitions(OpenGL3D PRIVATE $<$<CONFIG:Debug>:_ITERATOR_DEBUG_LEVEL=0>)
    target_compile_options(OpenGL3D PRIVATE $<$<CONFIG:Debug>:/Ob1>)
    #/RTC1 (runtime checks on every stack access) is what makes debug glm math crawl; /Ob1 can't be combined with it
    string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
endif()
