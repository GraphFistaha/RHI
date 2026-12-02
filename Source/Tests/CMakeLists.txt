set(this_target ${PROJECT_NAME}_Tests)

add_executable(${this_target})

# ----------------------- build library -------------------------

target_sources (${this_target}
PUBLIC
	"common.cpp"
)

find_package(Catch2 REQUIRED)

target_link_libraries(${this_target}
PRIVATE
	Catch2::Catch2WithMain
	RHI
)

add_test(NAME ${this_target} COMMAND $<TARGET_FILE:${this_target}>)

if (WIN32 AND RHI_BUILD_SHARED)
	# Make the built RHI DLL available when CTest launches the executable.
	set_tests_properties(${this_target} PROPERTIES
		ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:RHI>"
	)
endif()
