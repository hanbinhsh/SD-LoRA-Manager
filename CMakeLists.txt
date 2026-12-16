cmake_minimum_required(VERSION 3.19)

# Guard against Qt Creator auto-selecting an older clang-cl (< 20, e.g. libclang 17)
# for newly created Qt 6.x MSVC Kits when Visual Studio 2026 / MSVC 14.50+ STL is installed
# (which requires Clang 20+ or native MSVC cl.exe; otherwise fails with STL1000 / __builtin_verbose_trap).
if(WIN32 AND DEFINED CMAKE_CXX_COMPILER AND CMAKE_CXX_COMPILER MATCHES "clang-cl(\\.exe)?$")
    execute_process(
        COMMAND "${CMAKE_CXX_COMPILER}" --version
        OUTPUT_VARIABLE _sdlm_clang_ver_out
        ERROR_VARIABLE _sdlm_clang_ver_err
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_STRIP_TRAILING_WHITESPACE
    )
    set(_sdlm_clang_major "")
    if(_sdlm_clang_ver_out MATCHES "clang version ([0-9]+)\\.")
        set(_sdlm_clang_major "${CMAKE_MATCH_1}")
    endif()
    if(_sdlm_clang_major AND _sdlm_clang_major LESS 20)
        find_program(_sdlm_msvc_cl NAMES cl.exe)
        if(NOT _sdlm_msvc_cl AND DEFINED ENV{VCToolsInstallDir})
            find_program(_sdlm_msvc_cl NAMES cl.exe
                PATHS "$ENV{VCToolsInstallDir}/bin/Hostx64/x64" "$ENV{VCToolsInstallDir}/bin/Hostx86/x64"
                NO_DEFAULT_PATH)
        endif()
        if(_sdlm_msvc_cl)
            message(STATUS
                "[SD_LoRA_Manager] Detected clang-cl ${_sdlm_clang_major} (${CMAKE_CXX_COMPILER}), "
                "which is incompatible with MSVC 14.50+ STL. Automatically switching compiler to MSVC: ${_sdlm_msvc_cl}")
            set(CMAKE_CXX_COMPILER "${_sdlm_msvc_cl}" CACHE FILEPATH "C++ compiler" FORCE)
            if(DEFINED CMAKE_C_COMPILER AND CMAKE_C_COMPILER MATCHES "clang-cl(\\.exe)?$")
                set(CMAKE_C_COMPILER "${_sdlm_msvc_cl}" CACHE FILEPATH "C compiler" FORCE)
            endif()
            foreach(_sdlm_stale_var
                CMAKE_CXX_COMPILER_AR
                CMAKE_CXX_COMPILER_RANLIB
                CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS
                CMAKE_C_COMPILER_AR
                CMAKE_C_COMPILER_RANLIB
                CMAKE_C_COMPILER_CLANG_SCAN_DEPS
                CMAKE_LINKER
                CMAKE_MT
                CMAKE_RC_COMPILER)
                if(DEFINED ${_sdlm_stale_var} AND (${_sdlm_stale_var} MATCHES "NOTFOUND$" OR ${_sdlm_stale_var} MATCHES "(libclang|llvm-)"))
                    unset(${_sdlm_stale_var} CACHE)
                endif()
            endforeach()
        else()
            message(FATAL_ERROR
                "Incompatible compiler detected: ${CMAKE_CXX_COMPILER} (Clang ${_sdlm_clang_major} < 20) "
                "cannot compile with MSVC 14.50+ (VS 2026) STL headers (STL1000 / __builtin_verbose_trap), "
                "and MSVC cl.exe was not found in PATH.\n"
                "Fix in Qt Creator: Edit -> Preferences -> Kits -> select your Qt 6.x MSVC2022 64bit Kit -> "
                "change both C and C++ compilers from clang-cl to \"Microsoft Visual C++ Compiler (amd64)\", "
                "then clear CMake configuration and rebuild.")
        endif()
    endif()
endif()

project(SD_LoRA_Manager LANGUAGES CXX)

if(WIN32 AND MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS "20")
    message(FATAL_ERROR
        "Compiler ${CMAKE_CXX_COMPILER} (Clang ${CMAKE_CXX_COMPILER_VERSION}) is incompatible with MSVC 14.50+ STL "
        "(requires Clang 20+ or native MSVC cl.exe).\n"
        "Switch the Qt Creator Kit C/C++ compiler to \"Microsoft Visual C++ Compiler (amd64)\" (cl.exe), "
        "delete the stale CMakeCache.txt / clear CMake configuration, and reconfigure.")
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network Concurrent LinguistTools)

find_package(OpenSSL REQUIRED)

qt_standard_project_setup()

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

qt_add_lrelease(TS_FILES translations/app_zh_CN.ts translations/app_en_US.ts
    QM_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/i18n"
    QM_FILES_OUTPUT_VARIABLE app_qm_files
    MERGE_QT_TRANSLATIONS QT_TRANSLATION_CATALOGS qtbase)
add_library(app_i18n STATIC utils/applanguage.h utils/applanguage.cpp)
target_include_directories(app_i18n PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(app_i18n PUBLIC Qt6::Core)
qt_add_resources(app_i18n app_translations
    PREFIX "/i18n" BASE "${CMAKE_CURRENT_BINARY_DIR}/i18n" FILES ${app_qm_files})
qt_add_resources(app_i18n app_translation_catalog
    PREFIX "/i18n" BASE "${CMAKE_CURRENT_SOURCE_DIR}/translations" FILES translations/catalog.json)

qt_add_executable(SD_LoRA_Manager
    WIN32 MACOSX_BUNDLE
    main.cpp
    windows/mainwindow.cpp
    windows/mainwindow.h
    windows/mainwindow.ui
    core/modelitemroles.h
    core/modeltypes.h
    core/modelupdateinfo.h
    utils/downloadcache.h
    utils/downloadcache.cpp
    utils/downloadstatus.h
    utils/downloadstatus.cpp
    core/pathmodels.h
    core/metadatascantypes.h
    utils/modelmetadatacodec.h
    utils/modelmetadatacodec.cpp
    utils/modelbrowserurl.h
    utils/modelscanner.h
    utils/modelscanner.cpp
    utils/modelimagematcher.h
    utils/modelimagematcher.cpp
    utils/civarchiveparser.h
    utils/civarchiveparser.cpp
    utils/previewimagestore.h
    utils/previewimagestore.cpp
    utils/pathutils.h
    utils/pathutils.cpp
    utils/modelfilter.h
    utils/modelfilter.cpp
    utils/gallerymetadata.h
    utils/gallerymetadata.cpp
    utils/metadatainspection.h
    utils/metadatainspection.cpp
    utils/imagepresentation.h
    utils/imagepresentation.cpp
    utils/styleconstants.h
    utils/styleconstants.cpp
    utils/tagutils.h
    utils/tagutils.cpp
    utils/tagusage.h
    utils/tagusage.cpp
    utils/translationcsv.h
    utils/translationcsv.cpp
    utils/tagsearchindex.h
    utils/tagsearchindex.cpp
    widgets/tagsearchproxymodel.h
    widgets/tagsearchproxymodel.cpp
    widgets/gallerylistwidget.h
    widgets/galleryviewport.h
    utils/gallerytagindex.h
    widgets/gallerylistwidget.cpp
    utils/launchscriptparser.h
    utils/launchscriptparser.cpp
    utils/fileutils.h
    utils/fileutils.cpp
    utils/foldersyncengine.h
    utils/foldersyncengine.cpp
    utils/modellistcache.h
    utils/modellistcache.cpp
    utils/modeluserdatastore.h
    utils/modeluserdatastore.cpp
    utils/usergallerycache.h
    utils/usergallerycache.cpp
    utils/appconfigstore.h
    utils/appconfigstore.cpp
    utils/civitaiclient.h
    utils/civitaiclient.cpp
    services/appupdatechecker.h
    services/appupdatechecker.cpp
    services/previewdownloadqueue.h
    services/previewdownloadqueue.cpp
    services/metadatasyncservice.h
    services/metadatasyncservice.cpp
    services/modelupdatecoordinator.h
    services/modelupdatecoordinator.cpp
    services/translationdictionaryservice.h
    services/translationdictionaryservice.cpp
    services/sidebarcollectioncontroller.h
    services/sidebarcollectioncontroller.cpp
    services/heroblurcontroller.h
    services/heroblurcontroller.cpp
    widgets/flowlayout.h
    widgets/flowlayout.cpp
    widgets/highlightitemdelegate.h
    widgets/highlightitemdelegate.cpp
    pages/downloadspage.h
    pages/downloadspage.cpp
    pages/downloadspage.ui
    pages/downloadmanager.h
    pages/downloadmanager.cpp
    pages/settingspage.h
    pages/settingspage.cpp
    pages/settingspage.ui
    pages/aboutpage.h
    pages/aboutpage.cpp
    pages/aboutpage.ui
    pages/localmetaeditorpage.h
    pages/localmetaeditorpage.cpp
    pages/localmetaeditorpage.ui
    pages/usergallerypage.h
    pages/usergallerypage.cpp
    pages/usergallerypage.ui
    pages/homegallerypage.h
    pages/homegallerypage.cpp
    pages/homegallerypage.ui
    utils/imagemetadataparser.h
    utils/imagemetadataparser.cpp
    tools/comfyworkflowviewer.h
    tools/comfyworkflowviewer.cpp
    utils/tableviewstylehelper.h
    utils/tableviewstylehelper.cpp
    dialogs/pathlistdialog.h
    dialogs/pathlistdialog.cpp
    dialogs/pathlistdialog.ui
    tools/tagbrowserwidget.h
    tools/tagbrowserwidget.cpp
    tools/tagbrowsermodels.h
    tools/tagbrowserwidget.ui
    tools/llmpromptwidget.h
    utils/latestbackgroundjob.h
    utils/taskprogress.h
    tools/llmpromptwidget.cpp
    tools/llmpromptwidget.ui
    tools/prompttemplatelibrarywidget.h
    tools/prompttemplatelibrarywidget.cpp
    tools/prompttemplatelibrarywidget.ui
    dialogs/modelnotedialog.h
    dialogs/modelnotedialog.cpp
    dialogs/modelnotedialog.ui
    dialogs/imageviewerdialog.h
    dialogs/imageviewerdialog.cpp
    dialogs/imageviewerdialog.ui
    dialogs/launcherimportdialog.h
    dialogs/launcherimportdialog.cpp
    dialogs/launcherimportdialog.ui
    dialogs/textviewerdialog.h
    dialogs/textviewerdialog.cpp
    dialogs/textviewerdialog.ui
    dialogs/foldersyncdeletedialog.h
    dialogs/foldersyncdeletedialog.cpp
    dialogs/foldersyncdeletedialog.ui
    tools/usageanalysiswidget.h
    tools/usageanalysiswidget.cpp
    tools/usageanalysiswidget.ui
    utils/imageloader.h
    resources.qrc
    app.rc
    widgets/tagflowwidget.h
    widgets/chartwidgets.h
    tools/syncwidget.h
    tools/syncwidget.cpp
    tools/syncwidget.ui
    tools/promptparserwidget.h
    tools/promptparserwidget.cpp
    tools/promptparserwidget.ui
    tools/wd14historymodel.h
    tools/wd14historymodel.cpp
    tools/wd14tags.h
    tools/wd14tags.cpp
    tools/wd14batchmodel.h
    tools/wd14batchmodel.cpp
    tools/wd14thumbnails.h
    tools/wd14thumbnails.cpp
    pages/launcherwidget.h
    pages/launcherwidget.cpp
    pages/launcherwidget.ui
    dialogs/themeeditordialog.h
    dialogs/themeeditordialog.cpp
)

target_include_directories(SD_LoRA_Manager
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/windows
        ${CMAKE_CURRENT_SOURCE_DIR}/tools
        ${CMAKE_CURRENT_SOURCE_DIR}/pages
        ${CMAKE_CURRENT_SOURCE_DIR}/dialogs
        ${CMAKE_CURRENT_SOURCE_DIR}/utils
        ${CMAKE_CURRENT_SOURCE_DIR}/widgets
)

target_link_libraries(SD_LoRA_Manager
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt6::Network
        OpenSSL::SSL
        OpenSSL::Crypto
        Qt6::Concurrent
        app_i18n
)

option(BUILD_MODEL_LIST_CACHE_TESTS "Build model list cache regression tests" OFF)
option(BUILD_CORE_UTIL_TESTS "Build headless core utility regression tests" OFF)
if(BUILD_CORE_UTIL_TESTS)
    enable_testing()
    add_executable(core_utils_test
        tests/core_utils_test.cpp
        utils/civarchiveparser.cpp
        utils/civitaiclient.cpp
        utils/downloadcache.cpp
        utils/downloadstatus.cpp
        utils/fileutils.cpp
        utils/foldersyncengine.cpp
        utils/gallerymetadata.cpp
        utils/imagemetadataparser.cpp
        utils/metadatainspection.cpp
        utils/modelfilter.cpp
        utils/modelimagematcher.cpp
        utils/modellistcache.cpp
        utils/modelmetadatacodec.cpp
        utils/modelscanner.cpp
        utils/modeluserdatastore.cpp
        utils/pathutils.cpp
        utils/previewimagestore.cpp
        utils/tagutils.cpp
        utils/tagusage.cpp
        utils/usergallerycache.cpp
        utils/appconfigstore.cpp
        services/appupdatechecker.cpp
        services/modelupdatecoordinator.cpp)
    target_include_directories(core_utils_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(core_utils_test PRIVATE Qt6::Core Qt6::Gui Qt6::Network Qt6::Concurrent app_i18n)
    add_executable(wd14_models_test tests/wd14_models_test.cpp
        tools/wd14batchmodel.cpp tools/wd14historymodel.cpp tools/wd14thumbnails.cpp
        tools/wd14tags.cpp utils/tagutils.cpp utils/styleconstants.cpp)
    target_include_directories(wd14_models_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/utils)
    target_link_libraries(wd14_models_test PRIVATE Qt6::Widgets Qt6::Concurrent app_i18n)
    add_test(NAME wd14_models_test COMMAND wd14_models_test)
    set_tests_properties(wd14_models_test PROPERTIES TIMEOUT 30)
    foreach(group metadata matching scanner preview comfy tags archive paths_filters browser_urls inspection downloads folder_sync)
        add_test(NAME core_utils_${group} COMMAND core_utils_test ${group})
    endforeach()
endif()

option(BUILD_TAG_BROWSER_TESTS "Build offscreen tag search and editing tests" OFF)
option(BUILD_USAGE_ANALYSIS_TESTS "Build offscreen analysis tab and search tests" OFF)
if(BUILD_USAGE_ANALYSIS_TESTS)
    enable_testing()
    add_executable(usage_analysis_test tests/usage_analysis_test.cpp
        tools/usageanalysiswidget.cpp tools/usageanalysiswidget.ui widgets/chartwidgets.h
        utils/fileutils.cpp utils/gallerymetadata.cpp utils/imagemetadataparser.cpp
        utils/tagutils.cpp utils/styleconstants.cpp utils/tableviewstylehelper.cpp)
    target_include_directories(usage_analysis_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/utils ${CMAKE_CURRENT_SOURCE_DIR}/widgets)
    target_link_libraries(usage_analysis_test PRIVATE Qt6::Widgets Qt6::Concurrent)
    add_test(NAME usage_analysis_test COMMAND usage_analysis_test)
    set_tests_properties(usage_analysis_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)
endif()
option(BUILD_GALLERY_INTERACTION_TESTS "Build offscreen gallery hit testing tests" OFF)
if(BUILD_GALLERY_INTERACTION_TESTS)
    enable_testing()
    add_executable(gallery_interaction_test
        tests/gallery_interaction_test.cpp
        pages/usergallerypage.cpp pages/usergallerypage.h pages/usergallerypage.ui
        widgets/tagflowwidget.h widgets/flowlayout.cpp
        utils/gallerymetadata.cpp utils/imagemetadataparser.cpp utils/tagutils.cpp
        utils/modelimagematcher.cpp utils/imagepresentation.cpp utils/imageloader.h
        widgets/gallerylistwidget.h
        widgets/gallerylistwidget.cpp
        utils/styleconstants.cpp
        resources.qrc)
    target_include_directories(gallery_interaction_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/utils)
    target_link_libraries(gallery_interaction_test PRIVATE Qt6::Widgets Qt6::Concurrent)
    set_target_properties(gallery_interaction_test PROPERTIES
        AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/pages"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME gallery_interaction_test COMMAND gallery_interaction_test)
    set_tests_properties(gallery_interaction_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)

    add_executable(image_viewer_test
        tests/image_viewer_test.cpp
        dialogs/imageviewerdialog.cpp dialogs/imageviewerdialog.h dialogs/imageviewerdialog.ui)
    target_include_directories(image_viewer_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(image_viewer_test PRIVATE Qt6::Widgets Qt6::Concurrent)
    set_target_properties(image_viewer_test PROPERTIES
        AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/dialogs"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME image_viewer_test COMMAND image_viewer_test)
    set_tests_properties(image_viewer_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)
endif()

if(BUILD_TAG_BROWSER_TESTS)
    enable_testing()
    add_executable(tag_browser_test
        tests/tag_browser_test.cpp
        tools/tagbrowserwidget.cpp
        tools/tagbrowserwidget.h
        tools/tagbrowserwidget.ui
        widgets/tagsearchproxymodel.cpp
        widgets/tagsearchproxymodel.h
        utils/tagsearchindex.cpp
        utils/translationcsv.cpp
        utils/tagutils.cpp
        utils/tagusage.cpp
        utils/styleconstants.cpp
        utils/tableviewstylehelper.cpp
        resources.qrc)
    target_include_directories(tag_browser_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/utils)
    target_link_libraries(tag_browser_test PRIVATE Qt6::Widgets Qt6::Concurrent)
    set_target_properties(tag_browser_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests/tag-browser")
    add_test(NAME tag_browser_test COMMAND tag_browser_test)
    set_tests_properties(tag_browser_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)

    add_executable(template_picker_test
        tests/template_picker_test.cpp
        tools/prompttemplatelibrarywidget.cpp
        tools/prompttemplatelibrarywidget.h
        tools/prompttemplatelibrarywidget.ui
        widgets/tagflowwidget.h
        utils/appconfigstore.cpp
        utils/pathutils.cpp
        utils/imagemetadataparser.cpp
        utils/tagutils.cpp
        utils/tagusage.cpp
        utils/styleconstants.cpp
        utils/tableviewstylehelper.cpp
        resources.qrc)
    target_include_directories(template_picker_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/utils ${CMAKE_CURRENT_SOURCE_DIR}/widgets)
    target_link_libraries(template_picker_test PRIVATE Qt6::Widgets Qt6::Concurrent)
    set_target_properties(template_picker_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests/template-picker")
    add_test(NAME template_picker_test COMMAND template_picker_test)
    set_tests_properties(template_picker_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)
endif()

option(BUILD_LLM_CANDIDATE_TESTS "Build the offscreen LLM candidate scan test" OFF)
if(BUILD_LLM_CANDIDATE_TESTS)
    enable_testing()
    add_executable(llm_candidate_test tests/llm_candidate_test.cpp
        tools/llmpromptwidget.cpp tools/llmpromptwidget.ui
        utils/appconfigstore.cpp utils/pathutils.cpp utils/tagutils.cpp utils/styleconstants.cpp)
    target_include_directories(llm_candidate_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/utils)
    target_link_libraries(llm_candidate_test PRIVATE Qt6::Widgets Qt6::Concurrent Qt6::Network app_i18n)
    set_target_properties(llm_candidate_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests/llm-candidates")
    add_test(NAME llm_candidate_test COMMAND llm_candidate_test)
    set_tests_properties(llm_candidate_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)
endif()

option(BUILD_DOWNLOAD_RESTORE_TESTS "Build offscreen download cache restore tests" OFF)
if(BUILD_DOWNLOAD_RESTORE_TESTS)
    enable_testing()
    add_executable(download_restore_test
        tests/download_restore_test.cpp
        pages/downloadmanager.cpp
        pages/downloadmanager.h
        pages/downloadspage.cpp
        pages/downloadspage.h
        pages/downloadspage.ui
        utils/downloadcache.cpp
        utils/downloadstatus.cpp
        utils/fileutils.cpp
        utils/styleconstants.cpp
        utils/tableviewstylehelper.cpp
        resources.qrc)
    target_include_directories(download_restore_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/utils)
    target_link_libraries(download_restore_test PRIVATE Qt6::Widgets Qt6::Network Qt6::Concurrent)
    # Keep test page caches separate from the application's real config directory.
    set_target_properties(download_restore_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    add_test(NAME download_restore_test COMMAND download_restore_test)
    set_tests_properties(download_restore_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)
endif()

if(BUILD_MODEL_LIST_CACHE_TESTS)
    enable_testing()
    add_executable(model_list_cache_test tests/model_list_cache_test.cpp utils/modellistcache.cpp)
    target_include_directories(model_list_cache_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/utils)
    target_link_libraries(model_list_cache_test PRIVATE Qt6::Core)
    add_test(NAME model_list_cache_test COMMAND model_list_cache_test)
endif()

if(BUILD_CORE_UTIL_TESTS)
    add_executable(app_language_test
        tests/app_language_test.cpp
        pages/settingspage.cpp pages/settingspage.h pages/settingspage.ui
        pages/downloadspage.cpp pages/downloadspage.h pages/downloadspage.ui
        windows/mainwindow.ui tools/promptparserwidget.ui
        tools/prompttemplatelibrarywidget.ui tools/llmpromptwidget.ui
        tools/tagbrowserwidget.ui tools/syncwidget.ui tools/usageanalysiswidget.ui
        pages/launcherwidget.ui pages/aboutpage.ui pages/localmetaeditorpage.ui pages/usergallerypage.ui pages/homegallerypage.ui
        dialogs/modelnotedialog.ui dialogs/pathlistdialog.ui
        dialogs/imageviewerdialog.ui dialogs/launcherimportdialog.ui dialogs/foldersyncdeletedialog.ui
        widgets/gallerylistwidget.cpp widgets/gallerylistwidget.h
        utils/downloadstatus.cpp utils/styleconstants.cpp utils/tableviewstylehelper.cpp
        resources.qrc)
    target_include_directories(app_language_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/utils)
    target_compile_definitions(app_language_test PRIVATE TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(app_language_test PRIVATE Qt6::Widgets app_i18n)
    set_target_properties(app_language_test PROPERTIES
        AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/windows;${CMAKE_CURRENT_SOURCE_DIR}/pages;${CMAKE_CURRENT_SOURCE_DIR}/tools;${CMAKE_CURRENT_SOURCE_DIR}/dialogs"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests/language")
    add_test(NAME app_language_test COMMAND app_language_test)
    set_tests_properties(app_language_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)
endif()

foreach(test_target tag_browser_test template_picker_test download_restore_test gallery_interaction_test)
    if(TARGET ${test_target})
        target_link_libraries(${test_target} PRIVATE app_i18n)
    endif()
endforeach()

add_custom_command(TARGET SD_LoRA_Manager POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/scripts"
        "$<TARGET_FILE_DIR:SD_LoRA_Manager>/scripts")

include(GNUInstallDirs)

install(TARGETS SD_LoRA_Manager
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(DIRECTORY scripts DESTINATION .)

qt_generate_deploy_app_script(
    TARGET SD_LoRA_Manager
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})

