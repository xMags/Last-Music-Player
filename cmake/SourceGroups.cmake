# Folders for an IDE's project view.
#
# lmp_group_sources_by_folder(<target>)
#
# Shows the target's own files in the folders they have on disk (account,
# playback, qml/controls, ...) instead of flat "Source Files" and "Header
# Files" lists. Files from elsewhere in the repository (bundled assets, for
# example) appear under their path from the repository root. Generated files
# keep the IDE's default groups.
#
# Call it at the end of the CMakeLists.txt that creates the target, after
# every file has been added to it. Qt adds the QML and resource files of a
# module to the target only when it finalizes the target, after the directory
# has been processed; until then they are listed in two of its target
# properties, read here. If a Qt version renames those, the files appear at
# the top of the project instead of in their folders.

function(lmp_group_sources_by_folder target)
    get_target_property(target_dir ${target} SOURCE_DIR)

    set(candidates "")
    foreach(property IN ITEMS SOURCES _qt_deferred_files _qt_resource_source_files)
        get_target_property(files ${target} ${property})
        if(files)
            list(APPEND candidates ${files})
        endif()
    endforeach()

    set(own_files "")
    set(repo_files "")
    foreach(source IN LISTS candidates)
        # Generator expressions name files only known at build time.
        if(source MATCHES "^\\$<")
            continue()
        endif()
        cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${target_dir}" NORMALIZE
            OUTPUT_VARIABLE path)
        cmake_path(IS_PREFIX CMAKE_BINARY_DIR "${path}" NORMALIZE in_build_tree)
        if(in_build_tree)
            continue()
        endif()
        cmake_path(IS_PREFIX target_dir "${path}" NORMALIZE in_target_dir)
        cmake_path(IS_PREFIX CMAKE_SOURCE_DIR "${path}" NORMALIZE in_repo)
        if(in_target_dir)
            list(APPEND own_files "${path}")
        elseif(in_repo)
            list(APPEND repo_files "${path}")
        endif()
    endforeach()
    list(REMOVE_DUPLICATES own_files)
    list(REMOVE_DUPLICATES repo_files)

    if(own_files)
        source_group(TREE "${target_dir}" FILES ${own_files})
    endif()
    if(repo_files)
        source_group(TREE "${CMAKE_SOURCE_DIR}" FILES ${repo_files})
    endif()
endfunction()

# Replaces Qt's internal step that runs when a Qt target is finalized: it puts
# QML files in "Source Files" and resource files in "Resources". CMake creates
# those two groups before any other, and a file listed in an earlier group
# always stays there, so no later grouping could move them into folders.
# Qt's grouping of generated files is kept. If a Qt version stops calling
# this function, its flat grouping returns and nothing else changes.
function(_qt_internal_finalize_source_groups target)
    get_target_property(sources ${target} SOURCES)
    if(NOT sources)
        return()
    endif()

    get_target_property(source_dir ${target} SOURCE_DIR)
    get_target_property(binary_dir ${target} BINARY_DIR)
    get_property(generated_group GLOBAL PROPERTY AUTOGEN_SOURCE_GROUP)
    if(NOT generated_group)
        set(generated_group "Source Files/Generated")
    endif()

    foreach(source IN LISTS sources)
        string(GENEX_STRIP "${source}" source)
        if(source STREQUAL "")
            continue()
        endif()
        # As in Qt: a relative path names a file in the source folder if it
        # exists there, otherwise a generated one in the build folder. Asking
        # for a property of a path makes CMake record it as a source file, so
        # the path must be the real one.
        if(IS_ABSOLUTE "${source}")
            set(path "${source}")
        else()
            cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${source_dir}" NORMALIZE
                OUTPUT_VARIABLE path)
            if(NOT EXISTS "${path}")
                cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${binary_dir}" NORMALIZE
                    OUTPUT_VARIABLE path)
            endif()
        endif()
        get_source_file_property(is_generated "${path}" GENERATED)
        if(is_generated)
            source_group("${generated_group}" FILES "${path}")
        endif()
    endforeach()
endfunction()
