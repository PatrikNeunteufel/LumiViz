# ==============================================================================
# AssetSync.cmake — fuehrt asset/Asset.cmake aus (cmake -P, bei jedem Bau)
# ==============================================================================
#
#   cmake -DLUMI_ASSET_QUELLE=<Repo>/asset -DLUMI_ASSET_ZIEL=<Ordner der Exe>
#         -P asset/AssetSync.cmake
#
# Je Eintrag der Liste: kopieren, was fehlt oder sich geaendert hat; am Ziel
# entfernen, was nicht dazugehoert; leere Ordner aufraeumen. Angelegt und
# geloescht wird nur in den Zielordnern der Eintraege.
#
# WAS mitkommt, steht in Asset.cmake — nicht hier.
# ==============================================================================

cmake_minimum_required(VERSION 3.25)

if(NOT LUMI_ASSET_SOURCE OR NOT IS_DIRECTORY "${LUMI_ASSET_SOURCE}")
    message(FATAL_ERROR "[Asset] LUMI_ASSET_SOURCE is missing or is not a folder: '${LUMI_ASSET_SOURCE}'")
endif()
if(NOT LUMI_ASSET_TARGET)
    message(FATAL_ERROR "[Asset] LUMI_ASSET_TARGET is missing")
endif()

set(_lumi_asset_files 0)
set(_lumi_asset_copied 0)
set(_lumi_asset_removed 0)

function(lumi_asset range)
    cmake_parse_arguments(PARSE_ARGV 1 A "" "TO" "ONLY;WITHOUT")
    if(A_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "[Asset] ${range}: unknown argument '${A_UNPARSED_ARGUMENTS}'")
    endif()

    set(source "${LUMI_ASSET_SOURCE}/${range}")
    if(NOT IS_DIRECTORY "${source}")
        message(WARNING "[Asset] ${range}: asset/${range} is missing — nothing copied")
        return()
    endif()
    if(A_TO)
        set(target "${LUMI_ASSET_TARGET}/${A_TO}")
    else()
        set(target "${LUMI_ASSET_TARGET}/asset/${range}")
    endif()

    # --- was dazugehoert (Pfade relativ zum Bereich)
    set(expected "")
    if(A_ONLY)
        foreach(pattern IN LISTS A_ONLY)
            file(GLOB matches RELATIVE "${source}" "${source}/${pattern}")
            list(APPEND expected ${matches})
        endforeach()
    else()
        file(GLOB_RECURSE expected RELATIVE "${source}" "${source}/*")
    endif()
    set(files "")
    foreach(rel IN LISTS expected)
        if(IS_DIRECTORY "${source}/${rel}")
            continue()
        endif()
        get_filename_component(name "${rel}" NAME)
        if(name IN_LIST A_WITHOUT)
            continue()
        endif()
        list(APPEND files "${rel}")
    endforeach()
    list(REMOVE_DUPLICATES files)
    if(NOT files)
        message(WARNING "[Asset] ${range}: no match — check the patterns in asset/Asset.cmake")
    endif()

    # --- kopieren, was fehlt oder anders ist
    set(copied 0)
    foreach(rel IN LISTS files)
        set(fresh TRUE)
        if(EXISTS "${target}/${rel}")
            file(SHA1 "${source}/${rel}" a)
            file(SHA1 "${target}/${rel}" b)
            if(a STREQUAL b)
                set(fresh FALSE)
            endif()
        endif()
        if(fresh)
            get_filename_component(folder "${target}/${rel}" DIRECTORY)
            file(MAKE_DIRECTORY "${folder}")
            file(COPY_FILE "${source}/${rel}" "${target}/${rel}")
            math(EXPR copied "${copied} + 1")
        endif()
    endforeach()

    # --- entfernen, was am Ziel liegt und nicht dazugehoert
    set(removed 0)
    if(IS_DIRECTORY "${target}")
        # die Differenz in einem Zug: `IN_LIST` je Datei waere quadratisch — bei den
        # Akkorden (S137, ueber 6000 Dateien) rund 30 s je Bau
        file(GLOB_RECURSE foreign RELATIVE "${target}" "${target}/*")
        if(files)
            list(REMOVE_ITEM foreign ${files})
        endif()
        foreach(rel IN LISTS foreign)
            file(REMOVE "${target}/${rel}")
            math(EXPR removed "${removed} + 1")
        endforeach()
        # leere Ordner, die tiefsten zuerst
        file(GLOB_RECURSE folderList LIST_DIRECTORIES true RELATIVE "${target}" "${target}/*")
        list(SORT folderList ORDER DESCENDING)
        foreach(rel IN LISTS folderList)
            if(IS_DIRECTORY "${target}/${rel}")
                file(GLOB content "${target}/${rel}/*")
                if(NOT content)
                    file(REMOVE_RECURSE "${target}/${rel}")
                endif()
            endif()
        endforeach()
    endif()

    list(LENGTH files count)
    if(copied GREATER 0 OR removed GREATER 0)
        message(STATUS "[Asset] ${range}: ${count} files, ${copied} copied, ${removed} removed")
    endif()
    math(EXPR sum "${_lumi_asset_files} + ${count}")
    math(EXPR copiedSum "${_lumi_asset_copied} + ${copied}")
    math(EXPR removedSum "${_lumi_asset_removed} + ${removed}")
    set(_lumi_asset_files ${sum} PARENT_SCOPE)
    set(_lumi_asset_copied ${copiedSum} PARENT_SCOPE)
    set(_lumi_asset_removed ${removedSum} PARENT_SCOPE)
endfunction()

include("${CMAKE_CURRENT_LIST_DIR}/Asset.cmake")

message(STATUS "[Asset] ${_lumi_asset_files} files next to the exe, "
               "${_lumi_asset_copied} copied, ${_lumi_asset_removed} removed")
