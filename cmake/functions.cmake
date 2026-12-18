if(NOT TARGET copy_all_dlls)
    add_custom_target(copy_all_dlls ALL)
    set_target_properties(copy_all_dlls PROPERTIES FOLDER "Pre-Build")
endif()

function(add_imported_lib name include_dir lib_path dll_paths)
    add_library(${name} INTERFACE IMPORTED)
    set_target_properties(${name} PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${include_dir}"
        INTERFACE_LINK_LIBRARIES "${lib_path}"
    )

    foreach(dll_file IN LISTS dll_paths)
        if(EXISTS "${dll_file}")
            set(target_dir "${IXRAY_OUTPUT}")
            add_custom_command(TARGET copy_all_dlls PRE_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "${target_dir}"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${dll_file}" "${target_dir}/"
            )
        endif()
    endforeach()

    add_dependencies(${name} copy_all_dlls)
endfunction()

function(target_copy_dependency TARGET_NAME FILE_PATH)
    if(WIN32)
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${FILE_PATH}
                    ${IXRAY_OUTPUT}
        )
    else()
        get_filename_component(FILE_NAME ${FILE_PATH} NAME)
    
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E echo "Copying ${FILE_NAME}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different 
                ${FILE_PATH} 
                $<TARGET_FILE_DIR:${TARGET_NAME}>/${FILE_NAME}
            COMMENT "Copying ${FILE_NAME} to output directory"
        )
    endif()
endfunction()

function(download_single_header url filename)
    set(full_path "${EXTERNAL_INCLUDE_DIR}${filename}")
    
    if(NOT EXISTS "${full_path}")
        message(STATUS "Downloading ${filename}...")
        
        file(DOWNLOAD 
            "${url}" 
            "${full_path}"
            TLS_VERIFY ON
            STATUS download_status
            TIMEOUT 60
        )
        
        list(GET download_status 0 status_code)
        if(NOT status_code EQUAL 0)
            message(WARNING "Failed to download ${filename}")
        else()
            message(STATUS "Successfully downloaded ${filename}")
        endif()
    endif()
endfunction()

find_package(PkgConfig QUIET)

# Общая функция для скачивания и распаковки SDK
function(download_and_extract_sdk url zip_file out_dir)
    if(EXISTS "${zip_file}" AND EXISTS "${out_dir}/.extracted")
        return()
    endif()
    if(EXISTS "${zip_file}")
        execute_process(COMMAND "${CMAKE_COMMAND}" -E tar tf "${zip_file}"
            RESULT_VARIABLE invalid OUTPUT_QUIET ERROR_QUIET)
    endif()
    if(NOT EXISTS "${zip_file}" OR invalid)
        message(STATUS "Downloading ${url} ...")
        file(DOWNLOAD "${url}" "${zip_file}.part" STATUS status SHOW_PROGRESS)
        list(GET status 0 code)
        if(NOT code EQUAL 0)
            message(FATAL_ERROR "Download failed for ${url}: ${status}")
        endif()
        file(RENAME "${zip_file}.part" "${zip_file}")
    endif()
    file(MAKE_DIRECTORY "${out_dir}")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E tar xf "${zip_file}"
        WORKING_DIRECTORY "${out_dir}" RESULT_VARIABLE extraction)
    if(NOT extraction EQUAL 0)
        message(FATAL_ERROR "Cannot extract ${zip_file}. Check archive integrity.")
    endif()
    file(TOUCH "${out_dir}/.extracted")
endfunction()

# Папка с зависимостями
set(DEP_DIR ${CMAKE_BINARY_DIR}/dep)