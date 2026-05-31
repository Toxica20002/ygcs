# ##############################################################################
# ygcs server target
# ##############################################################################

# Clean Architecture layers
set(USECASE_SRC
    services/BucketUseCases.cc
    services/ObjectUseCases.cc
    services/UploadUseCases.cc
)

set(INFRA_SRC
    repositories/MemoryStorageRepository.cc
)

# Controllers
set(CTL_SRC
    controllers/BucketController.cc
    controllers/ObjectController.cc
    controllers/UploadController.cc
    controllers/DownloadController.cc
    controllers/InternalController.cc
)

aux_source_directory(filters FILTER_SRC)
aux_source_directory(plugins PLUGIN_SRC)

add_executable(ygcs
    main.cc
    ${USECASE_SRC}
    ${INFRA_SRC}
    ${CTL_SRC}
    ${FILTER_SRC}
    ${PLUGIN_SRC}
)

drogon_create_views(ygcs 
    ${CMAKE_CURRENT_SOURCE_DIR}/views
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_include_directories(ygcs
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ygcs
    PRIVATE
        Drogon::Drogon
        OpenSSL::Crypto
)
