set(MOD_NAME pwm)
string(TOUPPER ${MOD_NAME} MOD_NAME_UPPER)
add_library(usermod_${MOD_NAME} INTERFACE)

target_sources(usermod_${MOD_NAME} INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/../../../drivers/pwm/pwm.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../../drivers/pwm/pwm_cluster.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../../../drivers/pwm/pwm_alloc.cpp
    ${CMAKE_CURRENT_LIST_DIR}/pwm_alloc.c
)
pico_generate_pio_header(usermod_${MOD_NAME} ${CMAKE_CURRENT_LIST_DIR}/../../../drivers/pwm/pwm_cluster.pio)

target_include_directories(usermod_${MOD_NAME} INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../../../drivers/pwm/
)

target_compile_definitions(usermod_${MOD_NAME} INTERFACE
    MODULE_PWM_ENABLED=1
)

target_link_libraries(usermod INTERFACE usermod_${MOD_NAME})

# The pwm module, which exposes PWMCluster to Python. The driver above is always built for servo
# and motor, so a board calls `enable_pwm_cluster()` to add the module as well.
set(PWM_MODULE_DIR ${CMAKE_CURRENT_LIST_DIR})
function(enable_pwm_cluster)
    target_sources(usermod_pwm INTERFACE
        ${PWM_MODULE_DIR}/pwm.c
        ${PWM_MODULE_DIR}/pwm.cpp
    )
endfunction()