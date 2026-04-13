cmake_minimum_required(VERSION 3.20)
project(infinite_world LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare( #https://cmake.org/cmake/help/latest/module/FetchContent.html
    SFML #nom de la bibliothèque
    GIT_REPOSITORY https://github.com/sfml/sfml.git #source
    GIT_TAG 3.0.2 #version
)

FetchContent_MakeAvailable(SFML)

add_executable(infinite_world  #crée un executable(exe en binaire) à partir des fichiers sources listés
    src/main.cpp
)

target_link_libraries(infinite_world PRIVATE #ajoute les biliothèques
    SFML::Graphics
    SFML::Window
    SFML::System
    SFML::Audio
)

