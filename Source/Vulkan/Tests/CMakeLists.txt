find_package(Catch2 REQUIRED)

add_executable(RHI_Vulkan_Tests
    "DescriptorSetLayoutBuilder_test.cpp"
    "FastDynamicCast_test.cpp"
    "LegacySynchronization_test.cpp"
)

target_link_libraries(RHI_Vulkan_Tests
PRIVATE
    Catch2::Catch2WithMain
    RHI_vulkan_backend
    RHI_Interface
)
target_include_directories(RHI_Vulkan_Tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../..")
target_compile_definitions(RHI_Vulkan_Tests PRIVATE RHI_BUILD)

add_test(NAME RHI_Vulkan_Tests COMMAND $<TARGET_FILE:RHI_Vulkan_Tests>)

if (WIN32 AND RHI_BUILD_SHARED)
    # CTest runs the Vulkan tests outside the directory containing RHI.dll.
    set_tests_properties(RHI_Vulkan_Tests PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:RHI>"
    )
endif()
