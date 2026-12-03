// Include MicroPython API.
#include "py/runtime.h"

/***** Extern of Class Definition *****/
extern const mp_obj_type_t PWMCluster_type;

/***** Extern of Class Methods *****/
extern void PWMCluster_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind);
extern mp_obj_t PWMCluster_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *all_args);
extern mp_obj_t PWMCluster___del__(mp_obj_t self_in);
extern mp_obj_t PWMCluster_count(mp_obj_t self_in);
extern mp_obj_t PWMCluster_pin(mp_obj_t self_in, mp_obj_t channel_in);
extern mp_obj_t PWMCluster_duty(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw_args);
extern mp_obj_t PWMCluster_phase(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw_args);
extern mp_obj_t PWMCluster_inverted(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw_args);
extern mp_obj_t PWMCluster_frequency(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw_args);
extern mp_obj_t PWMCluster_load(mp_obj_t self_in);
