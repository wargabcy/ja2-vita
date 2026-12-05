find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-static)
add_library(SDL3::SDL3-shared INTERFACE IMPORTED)
target_link_libraries(SDL3::SDL3-shared INTERFACE SDL3::SDL3-static)
