#include "pwm.h"

/***** Methods *****/
MP_DEFINE_CONST_FUN_OBJ_1(PWMCluster___del___obj, PWMCluster___del__);
MP_DEFINE_CONST_FUN_OBJ_1(PWMCluster_count_obj, PWMCluster_count);
MP_DEFINE_CONST_FUN_OBJ_2(PWMCluster_pin_obj, PWMCluster_pin);
MP_DEFINE_CONST_FUN_OBJ_KW(PWMCluster_duty_obj, 2, PWMCluster_duty);
MP_DEFINE_CONST_FUN_OBJ_KW(PWMCluster_phase_obj, 2, PWMCluster_phase);
MP_DEFINE_CONST_FUN_OBJ_KW(PWMCluster_inverted_obj, 2, PWMCluster_inverted);
MP_DEFINE_CONST_FUN_OBJ_KW(PWMCluster_frequency_obj, 1, PWMCluster_frequency);
MP_DEFINE_CONST_FUN_OBJ_1(PWMCluster_load_obj, PWMCluster_load);

/***** Binding of Methods *****/
static const mp_rom_map_elem_t PWMCluster_locals_dict_table[] = {
    { MP_ROM_QSTR(MP_QSTR___del__), MP_ROM_PTR(&PWMCluster___del___obj) },
    { MP_ROM_QSTR(MP_QSTR_count), MP_ROM_PTR(&PWMCluster_count_obj) },
    { MP_ROM_QSTR(MP_QSTR_pin), MP_ROM_PTR(&PWMCluster_pin_obj) },
    { MP_ROM_QSTR(MP_QSTR_duty), MP_ROM_PTR(&PWMCluster_duty_obj) },
    { MP_ROM_QSTR(MP_QSTR_phase), MP_ROM_PTR(&PWMCluster_phase_obj) },
    { MP_ROM_QSTR(MP_QSTR_inverted), MP_ROM_PTR(&PWMCluster_inverted_obj) },
    { MP_ROM_QSTR(MP_QSTR_frequency), MP_ROM_PTR(&PWMCluster_frequency_obj) },
    { MP_ROM_QSTR(MP_QSTR_load), MP_ROM_PTR(&PWMCluster_load_obj) },
};

static MP_DEFINE_CONST_DICT(PWMCluster_locals_dict, PWMCluster_locals_dict_table);

/***** Class Definition *****/
#ifdef MP_DEFINE_CONST_OBJ_TYPE
MP_DEFINE_CONST_OBJ_TYPE(
    PWMCluster_type,
    MP_QSTR_pwm_cluster,
    MP_TYPE_FLAG_NONE,
    make_new, PWMCluster_make_new,
    print, PWMCluster_print,
    locals_dict, (mp_obj_dict_t*)&PWMCluster_locals_dict
);
#else
const mp_obj_type_t PWMCluster_type = {
    { &mp_type_type },
    .name = MP_QSTR_pwm_cluster,
    .print = PWMCluster_print,
    .make_new = PWMCluster_make_new,
    .locals_dict = (mp_obj_dict_t*)&PWMCluster_locals_dict,
};
#endif


/***** Globals Table *****/
static const mp_map_elem_t pwm_globals_table[] = {
    { MP_OBJ_NEW_QSTR(MP_QSTR___name__), MP_OBJ_NEW_QSTR(MP_QSTR_pwm) },
    { MP_OBJ_NEW_QSTR(MP_QSTR_PWMCluster), (mp_obj_t)&PWMCluster_type },
};
static MP_DEFINE_CONST_DICT(mp_module_pwm_globals, pwm_globals_table);

/***** Module Definition *****/
const mp_obj_module_t pwm_user_cmodule = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t*)&mp_module_pwm_globals,
};
#if MICROPY_VERSION <= 70144
MP_REGISTER_MODULE(MP_QSTR_pwm, pwm_user_cmodule, MODULE_PWM_ENABLED);
#else
MP_REGISTER_MODULE(MP_QSTR_pwm, pwm_user_cmodule);
#endif
