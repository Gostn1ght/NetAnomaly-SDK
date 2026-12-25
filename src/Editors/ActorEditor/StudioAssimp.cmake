# Pinned upstream Windows x64 release. Only the editor uses the Assimp C ABI.
set(assimp_dir "${CMAKE_BINARY_DIR}/assimp606")
set(headers "${assimp_dir}/include-src")
file(MAKE_DIRECTORY "${assimp_dir}")
find_package(Git REQUIRED)
if(NOT EXISTS "${headers}/include/assimp/scene.h")
    execute_process(COMMAND "${GIT_EXECUTABLE}" clone --filter=blob:none --sparse --depth 1 -b v6.0.6
        https://github.com/assimp/assimp.git "${headers}" COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${headers}" sparse-checkout set include COMMAND_ERROR_IS_FATAL ANY)
endif()
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${headers}" rev-parse HEAD OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT revision STREQUAL "a79ff6bbce54d3e01186a918dc6374ed55317426")
    message(FATAL_ERROR "Unexpected Assimp ABI revision")
endif()
configure_file("${headers}/include/assimp/config.h.in" "${assimp_dir}/assimp/config.h" @ONLY)
target_include_directories(ActorEditor PRIVATE "${assimp_dir}" "${headers}/include")
target_link_libraries(ActorEditor PRIVATE windowscodecs ole32 comdlg32)
file(DOWNLOAD "https://github.com/assimp/assimp/releases/download/v6.0.6/windows-x64-v6.0.6.zip"
    "${assimp_dir}/assimp606.zip" TLS_VERIFY ON
    EXPECTED_HASH SHA256=e610390f681f1afd3a8de88dd32162aa8e9be5a468176517db73ab0c42f75bcc)
file(ARCHIVE_EXTRACT INPUT "${assimp_dir}/assimp606.zip" DESTINATION "${assimp_dir}" PATTERNS "Release/assimp-vc145-mt.dll")
add_custom_command(TARGET ActorEditor POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${assimp_dir}/Release/assimp-vc145-mt.dll" "$<TARGET_FILE_DIR:ActorEditor>"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${headers}/LICENSE" "$<TARGET_FILE_DIR:ActorEditor>/Assimp-LICENSE.txt"
    VERBATIM)
