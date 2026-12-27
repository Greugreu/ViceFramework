# SPDX-License-Identifier: MPL-2.0
# Optional static services for the native loader. Never run the upstream
# build, install its application or fetch dependencies at game startup.
set(VF_VISE_ARCHIVE "" CACHE FILEPATH "Optional local copy of the pinned MIT source ZIP")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/vendor/versions.json" vf_lock)
string(JSON vf_commit GET "${vf_lock}" VISE)
string(JSON vf_hash GET "${vf_lock}" vise_source_zip_sha256)
set(vf_deps "${CMAKE_CURRENT_BINARY_DIR}/native-deps")
file(MAKE_DIRECTORY "${vf_deps}")
if(VF_VISE_ARCHIVE)
    set(vf_archive "${VF_VISE_ARCHIVE}")
else()
    set(vf_archive "${vf_deps}/VISE-${vf_commit}.zip")
    if(NOT EXISTS "${vf_archive}")
        file(DOWNLOAD "https://codeload.github.com/letilav0/VISE/zip/${vf_commit}"
             "${vf_archive}" EXPECTED_HASH "SHA256=${vf_hash}" TLS_VERIFY ON TIMEOUT 120)
    endif()
endif()
file(SHA256 "${vf_archive}" actual)
if(NOT actual STREQUAL vf_hash)
    message(FATAL_ERROR "The standalone source archive does not match vendor/versions.json")
endif()
set(vf_upstream "${vf_deps}/VISE-${vf_commit}/core")
file(ARCHIVE_EXTRACT INPUT "${vf_archive}" DESTINATION "${vf_deps}"
     PATTERNS "VISE-${vf_commit}/core/include/*" "VISE-${vf_commit}/core/src/*")
set(vf_src "${vf_upstream}/src")

# Preserve the common root-level save map across adapters. The standalone
# service only preloads its own active products and preserves unrelated rows.
file(READ "${vf_src}/native_items.cpp" vf_items)
set(vf_path_marker "    path += L\"vise_item_preload.txt\";")
set(vf_preload_marker "        parse_preload(text, [s](uint32_t h, uint32_t t) {")
foreach(marker IN ITEMS vf_path_marker vf_preload_marker)
    string(FIND "${vf_items}" "${${marker}}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "Unexpected upstream preload service")
    endif()
endforeach()
string(REPLACE "${vf_path_marker}" "    path = vf::native::preloadPath();" vf_items "${vf_items}")
string(REPLACE "${vf_preload_marker}"
    "${vf_preload_marker}\n            if (!vf::native::mayRestore(h, t)) return;"
    vf_items "${vf_items}")
file(CONFIGURE OUTPUT "${vf_deps}/item_service.cpp"
    CONTENT "#include \"preload_policy.hpp\"\n${vf_items}" @ONLY NEWLINE_STYLE LF)

add_library(vf_services STATIC
    "${vf_deps}/item_service.cpp"
    "${vf_src}/native_store.cpp"
    "${vf_src}/native_registry.cpp"
    "${vf_src}/weapon_register.cpp"
    "${vf_src}/fault_guard.cpp"
    "${vf_src}/hook_memory.cpp"
    "${vf_src}/thread_suspend.cpp"
    "${vf_src}/jump_hook.cpp"
    "${vf_src}/entry_hook.cpp"
    "${vf_src}/inline_hook.cpp")
target_compile_features(vf_services PRIVATE cxx_std_20)
target_include_directories(vf_services SYSTEM PUBLIC "${vf_upstream}/include")
target_include_directories(vf_services PRIVATE "${vf_src}" src/win vendor/vise)
target_compile_options(vf_services PRIVATE /utf-8 /permissive- /W3 /guard:cf /Gy /Gw)
add_library(vf_native SHARED src/win/native.cpp src/win/layer_api.cpp)
target_link_libraries(vf_native PRIVATE vf_sdk vf_services)
target_compile_definitions(vf_native PRIVATE VF_NATIVE_WARDROBE=1)
set_target_properties(vf_native PROPERTIES OUTPUT_NAME "ViceFramework" ARCHIVE_OUTPUT_NAME "vf_native")
vf_options(vf_native)
