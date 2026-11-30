cmake_minimum_required(VERSION 3.20)
if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
endif()
project(mirage_api_gateway LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Drogon CONFIG REQUIRED)
add_executable(mirage-api-gateway main.cpp Routes.cpp ApiDocumentation.cpp)
target_link_libraries(mirage-api-gateway PRIVATE Drogon::Drogon)

set(documentation_files
    index.html portal.css portal.js openapi.json swagger.html swagger-initializer.js
    swagger-ui.css swagger-ui-bundle.js LICENSE VENDOR.md)
foreach(file IN LISTS documentation_files)
    configure_file("docs/${file}" "${CMAKE_CURRENT_BINARY_DIR}/docs/${file}" COPYONLY)
    foreach(configuration IN LISTS CMAKE_CONFIGURATION_TYPES)
        configure_file("docs/${file}" "${CMAKE_CURRENT_BINARY_DIR}/${configuration}/docs/${file}" COPYONLY)
    endforeach()
endforeach()

include(CTest)
if(BUILD_TESTING)
    add_executable(gateway-routes-test tests/test_routes.cpp Routes.cpp)
    target_include_directories(gateway-routes-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(gateway-routes-test PRIVATE Drogon::Drogon)
    add_test(NAME gateway_routes COMMAND gateway-routes-test)

    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME gateway_http
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_gateway.py"
                    "$<TARGET_FILE:mirage-api-gateway>")
        set_tests_properties(gateway_http PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 35)
    endif()
endif()
