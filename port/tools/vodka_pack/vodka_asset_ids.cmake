# Generate the Demo's zero-based VODKA archive constants from the canonical
# CODE/LINKER/VODKA.TXT manifest. This is a configure-time Toolset generator:
# the exact manifest identity is checked before any archive packaging target
# can run.

set(VOODKA_ASSET_MANIFEST_SHA256
    "299803c86848f1fe26b5c56a0b048940eadd68d7423d46ebde3587c6df0a2622")

function(voodka_generate_asset_ids manifest asset_root output result_var error_var)
    set(_error "")
    if(NOT EXISTS "${manifest}")
        set(_error "asset manifest does not exist: ${manifest}")
    endif()
    if(NOT IS_DIRECTORY "${asset_root}")
        set(_error "asset root does not exist: ${asset_root}")
    endif()
    if(_error)
        set(${result_var} FALSE PARENT_SCOPE)
        set(${error_var} "${_error}" PARENT_SCOPE)
        return()
    endif()

    file(STRINGS "${manifest}" _manifest_lines)
    if(NOT _manifest_lines)
        set(_error "asset manifest is empty: ${manifest}")
    else()
        list(POP_FRONT _manifest_lines _declared_count)
        string(STRIP "${_declared_count}" _declared_count)
        if(NOT _declared_count MATCHES "^[0-9]+$")
            set(_error "asset manifest has an invalid entry count: ${manifest}")
        else()
            list(LENGTH _manifest_lines _actual_count)
            if(NOT "${_actual_count}" STREQUAL "${_declared_count}")
                set(_error
                    "asset manifest declares ${_declared_count} entries but lists ${_actual_count}")
            elseif(_declared_count GREATER 1000)
                set(_error "asset manifest exceeds the 1000-entry archive table")
            endif()
        endif()
    endif()

    set(_seen_paths)
    set(_seen_symbols)
    set(_canonical "${_declared_count}\n")
    string(CONCAT _generated
        "; Generated from canonical CODE/LINKER/VODKA.TXT. Do not edit.\n"
        "; Values are zero-based positions in the byte-compatible archive.\n")
    set(_index 0)
    if(NOT _error)
        foreach(_entry IN LISTS _manifest_lines)
            string(STRIP "${_entry}" _entry)
            string(REPLACE "\\" "/" _normalized "${_entry}")
            if(NOT _normalized MATCHES "^[Dd][Aa][Nn][Ee]/[^/]+$")
                set(_error "manifest entry must be one file below DANE/: ${_entry}")
                break()
            endif()

            string(TOLOWER "${_normalized}" _path_key)
            if(_path_key IN_LIST _seen_paths)
                set(_error "duplicate manifest entry (case-insensitive): ${_entry}")
                break()
            endif()
            list(APPEND _seen_paths "${_path_key}")

            string(REGEX REPLACE "^[Dd][Aa][Nn][Ee]/" "" _filename "${_normalized}")
            set(_asset_path "${asset_root}/${_filename}")
            if(NOT EXISTS "${_asset_path}")
                set(_error "manifest asset is missing: ${_asset_path}")
                break()
            endif()

            string(REGEX REPLACE "^_+" "" _symbol_source "${_filename}")
            string(REGEX REPLACE "[^A-Za-z0-9]" "_" _symbol "${_symbol_source}")
            string(TOUPPER "${_symbol}" _symbol)
            if(_symbol IN_LIST _seen_symbols)
                set(_error "manifest filenames collide after ID normalization: ${_filename}")
                break()
            endif()
            list(APPEND _seen_symbols "${_symbol}")

            string(APPEND _canonical "${_entry}\n")
            string(APPEND _generated
                "%define VOODKA_ASSET_${_symbol} ${_index} ; ${_entry}\n")
            math(EXPR _index "${_index} + 1")
        endforeach()
    endif()

    if(NOT _error)
        string(SHA256 _manifest_hash "${_canonical}")
        if(NOT "${_manifest_hash}" STREQUAL "${VOODKA_ASSET_MANIFEST_SHA256}")
            set(_error
                "VODKA.TXT order/spelling differs from the approved archive identity (SHA-256 ${_manifest_hash})")
        endif()
    endif()

    if(_error)
        set(${result_var} FALSE PARENT_SCOPE)
        set(${error_var} "${_error}" PARENT_SCOPE)
        return()
    endif()

    get_filename_component(_output_dir "${output}" DIRECTORY)
    file(MAKE_DIRECTORY "${_output_dir}")
    set(_existing "")
    if(EXISTS "${output}")
        file(READ "${output}" _existing)
    endif()
    if(NOT "${_existing}" STREQUAL "${_generated}")
        file(WRITE "${output}" "${_generated}")
    endif()
    set(${result_var} TRUE PARENT_SCOPE)
    set(${error_var} "" PARENT_SCOPE)
endfunction()

if(DEFINED VOODKA_ASSET_MANIFEST AND DEFINED VOODKA_ASSET_ROOT
   AND DEFINED VOODKA_ASSET_IDS_OUTPUT)
    voodka_generate_asset_ids(
        "${VOODKA_ASSET_MANIFEST}"
        "${VOODKA_ASSET_ROOT}"
        "${VOODKA_ASSET_IDS_OUTPUT}"
        _voodka_asset_ids_ok
        _voodka_asset_ids_error)
    if(NOT _voodka_asset_ids_ok)
        message(FATAL_ERROR "Cannot generate VODKA asset IDs: ${_voodka_asset_ids_error}")
    endif()
    message(STATUS "Generated 76 Demo asset IDs from canonical VODKA.TXT")
endif()
