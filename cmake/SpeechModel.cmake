# Gets the model for speech recognition and puts it beside the apps. It understands English, and is the one
# that Spark3D uses. The sound never leaves the computer.

set(_name ggml-small.en-q5_1.bin)
set(_revision 5359861c739e955e79d9a303bcbc70fb988958b1)
set(_sha256 bfdff4894dcb76bbf647d56263ea2a96645423f1669176f4844a1bf8e478ad30)

# Shared by the debug and the release build, because it has 190 MB.
set(_file "${PROJECT_SOURCE_DIR}/build/tools/speech/${_name}")
if(NOT EXISTS "${_file}")
    message(STATUS "Downloading the model for speech recognition")
    file(DOWNLOAD "https://huggingface.co/ggerganov/whisper.cpp/resolve/${_revision}/${_name}" "${_file}.part"
        EXPECTED_HASH SHA256=${_sha256} TLS_VERIFY ON)
    file(RENAME "${_file}.part" "${_file}")
endif()

file(MAKE_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/speech")
if(NOT EXISTS "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/speech/${_name}")
    file(CREATE_LINK "${_file}" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/speech/${_name}" COPY_ON_ERROR)
endif()
