cmake_minimum_required(VERSION 3.5)
project(ygcs_test CXX)

find_package(OpenSSL REQUIRED)

set(TEST_SRC
    test_main.cc
    test_bucket_usecases.cc
    test_object_usecases.cc
    test_memory_repository.cc
)

set(IMPL_SRC
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/server/services/BucketUseCases.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/server/services/ObjectUseCases.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/server/services/UploadUseCases.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/server/repositories/MemoryStorageRepository.cc
)

add_executable(${PROJECT_NAME} ${TEST_SRC} ${IMPL_SRC})

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src/server
)

# ##############################################################################
# If you include the drogon source code locally in your project, use this method
# to add drogon
# target_link_libraries(${PROJECT_NAME} PRIVATE drogon)
#
# and comment out the following lines
target_link_libraries(${PROJECT_NAME}
    PRIVATE
        Drogon::Drogon
        OpenSSL::Crypto
)

ParseAndAddDrogonTests(${PROJECT_NAME})
