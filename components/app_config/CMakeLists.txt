idf_component_register(SRCS "app_config.c"
                       INCLUDE_DIRS "include")

# Secrets come from the git-ignored .env at the repo root and are compiled in
# through a generated header that only app_config.c includes.
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    set(env_file "${CMAKE_CURRENT_LIST_DIR}/../../.env")
    set(generated_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
    idf_build_get_property(python PYTHON)

    if(NOT EXISTS "${env_file}")
        message(WARNING "No .env file found: building without Wi-Fi networks. Copy .env.example to .env.")
    endif()
    execute_process(
        COMMAND ${python} "${CMAKE_CURRENT_LIST_DIR}/gen_secrets.py" "${env_file}" "${generated_dir}/secrets.h"
        RESULT_VARIABLE gen_result)
    if(NOT gen_result EQUAL 0)
        message(FATAL_ERROR "Could not generate secrets.h from ${env_file}")
    endif()

    # Also run it on every build, so creating or editing .env takes effect without
    # reconfiguring. The script rewrites secrets.h only when its content changes.
    add_custom_target(app_config_secrets
        COMMAND ${python} "${CMAKE_CURRENT_LIST_DIR}/gen_secrets.py" "${env_file}" "${generated_dir}/secrets.h"
        BYPRODUCTS "${generated_dir}/secrets.h"
        COMMENT "Reading .env"
        VERBATIM)
    add_dependencies(${COMPONENT_LIB} app_config_secrets)
    target_include_directories(${COMPONENT_LIB} PRIVATE "${generated_dir}")
endif()
