# Translations: one Qt Linguist file per language
# (translations/freesbee-media_<lang>.ts), compiled to .qm files that
# freesbee-media loads at startup. Needs Qt LinguistTools (qt6-tools on
# FreeBSD); without it, the app builds in English only.
#
# To refresh strings after editing sources:
#   cmake --build build --target media_update_translations

find_package(Qt6 6.7 QUIET COMPONENTS LinguistTools)
if(NOT Qt6LinguistTools_FOUND)
    message(STATUS "freesbee-media: Qt LinguistTools (6.7+) NOT found, building without translations")
    return()
endif()

set(media_ts_files
    ${CMAKE_CURRENT_SOURCE_DIR}/freesbee-media_pt_BR.ts
)

# Only one playback engine is compiled; list them all, so lupdate does not
# drop the others' strings.
qt_add_lupdate(
    SOURCE_TARGETS media_core freesbee-media
    SOURCES
        ${PROJECT_SOURCE_DIR}/src/media_controller.cpp
        ${PROJECT_SOURCE_DIR}/src/mpv_video_item.cpp
    TS_FILES ${media_ts_files}
    NO_GLOBAL_TARGET
    LUPDATE_TARGET media_update_translations
    OPTIONS -no-obsolete -locations relative
)

qt_add_lrelease(
    TS_FILES ${media_ts_files}
    QM_FILES_OUTPUT_VARIABLE media_qm_files
    OPTIONS -silent
)

set_source_files_properties(${media_qm_files} PROPERTIES GENERATED TRUE)
add_custom_target(media_translations ALL DEPENDS ${media_qm_files})
foreach(qm IN LISTS media_qm_files)
    get_filename_component(name ${qm} NAME)
    add_custom_command(TARGET media_translations POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${qm} ${CMAKE_BINARY_DIR}/translations/${name})
endforeach()

install(FILES ${media_qm_files}
    DESTINATION ${CMAKE_INSTALL_DATADIR}/freesbee-media/translations)
