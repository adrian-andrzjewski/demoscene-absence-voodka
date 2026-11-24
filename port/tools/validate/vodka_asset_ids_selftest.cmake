cmake_minimum_required(VERSION 3.24)

foreach(_required
        VOODKA_ASSET_MANIFEST
        VOODKA_ASSET_ROOT
        VOODKA_ASSET_IDS_SCRIPT
        VOODKA_PORT_ROOT
        VOODKA_ASSET_IDS_TEST_DIR)
    if(NOT DEFINED ${_required})
        message(FATAL_ERROR "Missing -D${_required}=... argument")
    endif()
endforeach()

file(GLOB_RECURSE _demo_asm_sources LIST_DIRECTORIES FALSE
    "${VOODKA_PORT_ROOT}/core/parts/*.asm"
    "${VOODKA_PORT_ROOT}/core/parts/*.inc"
    "${VOODKA_PORT_ROOT}/demo/voodka/*.asm"
    "${VOODKA_PORT_ROOT}/demo/voodka/*.inc")
foreach(_source IN LISTS _demo_asm_sources)
    file(STRINGS "${_source}" _source_lines)
    foreach(_line IN LISTS _source_lines)
        if(_line MATCHES "^[ \t]*(vodka|texsel_from_vodka)[ \t]+[0-9]+[ \t]*,")
            message(FATAL_ERROR "Numeric VODKA lookup remains in Demo source: ${_source}: ${_line}")
        endif()
    endforeach()
endforeach()

include("${VOODKA_ASSET_IDS_SCRIPT}")
file(MAKE_DIRECTORY "${VOODKA_ASSET_IDS_TEST_DIR}")

set(_generated "${VOODKA_ASSET_IDS_TEST_DIR}/canonical.inc")
voodka_generate_asset_ids(
    "${VOODKA_ASSET_MANIFEST}"
    "${VOODKA_ASSET_ROOT}"
    "${_generated}"
    _generated_ok
    _generated_error)
if(NOT _generated_ok)
    message(FATAL_ERROR "Canonical manifest generation failed: ${_generated_error}")
endif()

file(STRINGS "${VOODKA_ASSET_MANIFEST}" _manifest_lines)
set(_manifest_file_lines ${_manifest_lines})
list(POP_FRONT _manifest_lines _declared_count)
file(STRINGS "${_generated}" _id_lines REGEX "^%define VOODKA_ASSET_")
list(LENGTH _id_lines _generated_count)
if(NOT "${_generated_count}" STREQUAL "${_declared_count}")
    message(FATAL_ERROR
        "Generated ${_generated_count} IDs for a ${_declared_count}-entry manifest")
endif()

file(READ "${_generated}" _generated_text)
set(_index 0)
foreach(_entry IN LISTS _manifest_lines)
    string(STRIP "${_entry}" _entry)
    string(REPLACE "\\" "/" _normalized "${_entry}")
    string(REGEX REPLACE "^[Dd][Aa][Nn][Ee]/" "" _filename "${_normalized}")
    string(REGEX REPLACE "^_+" "" _symbol_source "${_filename}")
    string(REGEX REPLACE "[^A-Za-z0-9]" "_" _symbol "${_symbol_source}")
    string(TOUPPER "${_symbol}" _symbol)
    string(FIND "${_generated_text}"
        "%define VOODKA_ASSET_${_symbol} ${_index} ; ${_entry}"
        _id_position)
    if(_id_position LESS 0)
        message(FATAL_ERROR "Generated ID/index mismatch at ${_index}: ${_entry}")
    endif()
    math(EXPR _index "${_index} + 1")
endforeach()

function(expect_generator_failure label manifest_text expected_diagnostic)
    set(_manifest "${VOODKA_ASSET_IDS_TEST_DIR}/${label}.txt")
    set(_output "${VOODKA_ASSET_IDS_TEST_DIR}/${label}.inc")
    file(REMOVE "${_output}")
    file(WRITE "${_manifest}" "${manifest_text}")
    execute_process(
        COMMAND "${CMAKE_COMMAND}"
                "-DVOODKA_ASSET_MANIFEST=${_manifest}"
                "-DVOODKA_ASSET_ROOT=${VOODKA_ASSET_ROOT}"
                "-DVOODKA_ASSET_IDS_OUTPUT=${_output}"
                -P "${VOODKA_ASSET_IDS_SCRIPT}"
        RESULT_VARIABLE _result
        OUTPUT_VARIABLE _stdout
        ERROR_VARIABLE _stderr)
    if("${_result}" STREQUAL "0")
        message(FATAL_ERROR "${label}: invalid manifest unexpectedly generated IDs")
    endif()
    string(FIND "${_stdout}${_stderr}" "${expected_diagnostic}" _diagnostic_position)
    if(_diagnostic_position LESS 0)
        message(FATAL_ERROR
            "${label}: expected diagnostic '${expected_diagnostic}', got '${_stdout}${_stderr}'")
    endif()
    if(EXISTS "${_output}")
        message(FATAL_ERROR "${label}: failed generation left an output file")
    endif()
endfunction()

set(_reordered ${_manifest_file_lines})
list(GET _reordered 1 _first_entry)
list(GET _reordered 2 _second_entry)
list(REMOVE_AT _reordered 1 2)
list(INSERT _reordered 1 "${_second_entry}")
list(INSERT _reordered 2 "${_first_entry}")
string(JOIN "\n" _reordered_text ${_reordered})
expect_generator_failure("reordered" "${_reordered_text}\n"
    "approved archive identity")

set(_duplicated ${_manifest_file_lines})
list(REMOVE_AT _duplicated 2)
list(INSERT _duplicated 2 "${_first_entry}")
string(JOIN "\n" _duplicated_text ${_duplicated})
expect_generator_failure("duplicated" "${_duplicated_text}\n"
    "duplicate manifest entry")

set(_missing_file ${_manifest_file_lines})
list(REMOVE_AT _missing_file 2)
list(INSERT _missing_file 2 "dane\\asset_that_does_not_exist.dat")
string(JOIN "\n" _missing_file_text ${_missing_file})
expect_generator_failure("missing-file" "${_missing_file_text}\n"
    "manifest asset is missing")

set(_missing_row ${_manifest_file_lines})
list(REMOVE_AT _missing_row 2)
string(JOIN "\n" _missing_row_text ${_missing_row})
expect_generator_failure("missing-row" "${_missing_row_text}\n"
    "lists 75")

message(STATUS "VODKA asset IDs: all 76 indices validated; Demo has no numeric lookups; reordered, duplicate, and missing manifests rejected")
