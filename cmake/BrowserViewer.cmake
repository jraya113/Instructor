# Packs the viewer for browsers into one ordinary script, with three.js inside. Pages that were opened from a disk cannot
# load JavaScript modules. Gets three.js and the packer esbuild as archives from the npm registry, so that nobody needs
# Node.js to build the apps. Both have the MIT license. Only three.js ends up in the viewer.
#
# Afterwards the target instructor_browser_viewer writes index.html, viewer.css and viewer.js into INSTRUCTOR_VIEWER_FOLDER.

function(instructor_get_npm_package name version archive sha512)
    # Shared by the debug and the release build.
    set(_folder "${PROJECT_SOURCE_DIR}/build/tools/${name}-${version}")
    if(NOT EXISTS "${_folder}/package/package.json")
        message(STATUS "Downloading ${name} ${version}")
        set(_download "${PROJECT_SOURCE_DIR}/build/tools/${name}-${version}.tgz")
        file(DOWNLOAD "https://registry.npmjs.org/${archive}" "${_download}" EXPECTED_HASH SHA512=${sha512} TLS_VERIFY ON)
        file(ARCHIVE_EXTRACT INPUT "${_download}" DESTINATION "${_folder}")
        file(REMOVE "${_download}")
    endif()
endfunction()

set(_three 0.188.0)
set(_esbuild 0.28.2)
instructor_get_npm_package(three ${_three} three/-/three-${_three}.tgz
    19a8af9aa8006a772177925cc37a95d8163a1f05a3909b180c8b86ecc1c534089516aac9263814b5947ec1f08d3487e859bee9146708e67cb0cdf7b2bc26a662)
if(WIN32)
    instructor_get_npm_package(esbuild-win32-x64 ${_esbuild} @esbuild/win32-x64/-/win32-x64-${_esbuild}.tgz
        e5e6e9c6bde758cceb2ffae7508ef9e4992e79ed1b1cbfc6ab459317d96f729bfbdf0029e5ebbc31f0548162bd6e15af6638fbc97f1eb5fffcb48f0d7b2ebde6)
    set(_packer "${PROJECT_SOURCE_DIR}/build/tools/esbuild-win32-x64-${_esbuild}/package/esbuild.exe")
else()
    instructor_get_npm_package(esbuild-linux-x64 ${_esbuild} @esbuild/linux-x64/-/linux-x64-${_esbuild}.tgz
        e314d9af5154992a105b85c85a68addedcd0ad44d933e3773f45d5f3144e298179d177c8ef178ef74fb56d9bcdc3122e7d0f610d0551247e588603d517c03f1d)
    set(_packer "${PROJECT_SOURCE_DIR}/build/tools/esbuild-linux-x64-${_esbuild}/package/bin/esbuild")
endif()

set(INSTRUCTOR_VIEWER_FOLDER "${PROJECT_BINARY_DIR}/browser_viewer")
set(_from "${PROJECT_SOURCE_DIR}/apps/browser/viewer")
set(_three_folder "${PROJECT_SOURCE_DIR}/build/tools/three-${_three}/package")
add_custom_command(
    OUTPUT "${INSTRUCTOR_VIEWER_FOLDER}/viewer.js"
    COMMAND "${_packer}" "${_from}/viewer.js" --bundle --format=iife --minify --target=es2022 --charset=utf8 --legal-comments=eof
        --log-level=warning "--alias:three=${_three_folder}/build/three.module.js"
        "--alias:three/addons=${_three_folder}/examples/jsm" "--outfile=${INSTRUCTOR_VIEWER_FOLDER}/viewer.js"
    DEPENDS "${_from}/viewer.js" "${_from}/answers.js" "${_from}/bending.js" "${_from}/feedback.js" "${_from}/look.js" "${_from}/model_view.js"
        "${_from}/part_lines.js" "${_from}/progress.js" "${_from}/question.js" "${_from}/screen_picture.js" "${CMAKE_CURRENT_LIST_FILE}"
    COMMENT "Packing the viewer for browsers"
    VERBATIM
)
foreach(_name index.html viewer.css)
    add_custom_command(
        OUTPUT "${INSTRUCTOR_VIEWER_FOLDER}/${_name}"
        COMMAND "${CMAKE_COMMAND}" -E copy "${_from}/${_name}" "${INSTRUCTOR_VIEWER_FOLDER}/${_name}"
        DEPENDS "${_from}/${_name}"
        VERBATIM
    )
endforeach()
set(INSTRUCTOR_VIEWER_FILES
    "${INSTRUCTOR_VIEWER_FOLDER}/index.html" "${INSTRUCTOR_VIEWER_FOLDER}/viewer.css" "${INSTRUCTOR_VIEWER_FOLDER}/viewer.js")
add_custom_target(instructor_browser_viewer DEPENDS ${INSTRUCTOR_VIEWER_FILES})
