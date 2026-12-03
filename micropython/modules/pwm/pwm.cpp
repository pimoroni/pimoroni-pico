#include "drivers/pwm/pwm_cluster.hpp"
#include "micropython/modules/util.hpp"


using namespace pimoroni;

extern "C" {
#include "pwm.h"
#include "py/builtin.h"
#include "py/mphal.h"
#include "py/objint.h"
#include "extmod/modmachine.h"


/********** PWMCluster **********/

// The frequency range accepted, the same as MotorCluster's
static constexpr float MIN_FREQUENCY = 10.0f;
static constexpr float MAX_FREQUENCY = 200000.0f;
static constexpr float DEFAULT_FREQUENCY = 1000.0f;

/***** Variables Struct *****/
typedef struct _PWMCluster_obj_t {
    mp_obj_base_t base;
    PWMCluster* cluster;
    float* duties;      // Each channel's duty as set, kept so a frequency change can rescale it
    float* phases;      // Each channel's phase as set, a fraction of the period
    float frequency;
} _PWMCluster_obj_t;


/***** Helpers *****/
static uint8_t PWMCluster_channel_from_obj(_PWMCluster_obj_t *self, mp_obj_t object) {
    int channel = mp_obj_get_int(object);
    int channel_count = (int)self->cluster->get_chan_count();
    if(channel < 0 || channel >= channel_count) {
        mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("channel out of range. Expected 0 to %d"), channel_count - 1);
    }
    return (uint8_t)channel;
}

static float PWMCluster_clamp_fraction(mp_obj_t object) {
    float value = mp_obj_get_float(object);
    return MIN(MAX(value, 0.0f), 1.0f);
}

static void PWMCluster_set_duty(_PWMCluster_obj_t *self, uint8_t channel, mp_obj_t value) {
    self->duties[channel] = PWMCluster_clamp_fraction(value);
    self->cluster->set_chan_level(channel, (uint32_t)(self->duties[channel] * (float)self->cluster->get_wrap()), false);
}

static mp_obj_t PWMCluster_get_duty(_PWMCluster_obj_t *self, uint8_t channel) {
    return mp_obj_new_float(self->duties[channel]);
}

static void PWMCluster_set_phase(_PWMCluster_obj_t *self, uint8_t channel, mp_obj_t value) {
    self->phases[channel] = PWMCluster_clamp_fraction(value);
    self->cluster->set_chan_offset(channel, (uint32_t)(self->phases[channel] * (float)self->cluster->get_wrap()), false);
}

static mp_obj_t PWMCluster_get_phase(_PWMCluster_obj_t *self, uint8_t channel) {
    return mp_obj_new_float(self->phases[channel]);
}

static void PWMCluster_set_inverted(_PWMCluster_obj_t *self, uint8_t channel, mp_obj_t value) {
    self->cluster->set_chan_polarity(channel, mp_obj_is_true(value), false);
}

static mp_obj_t PWMCluster_get_inverted(_PWMCluster_obj_t *self, uint8_t channel) {
    return mp_obj_new_bool(self->cluster->get_chan_polarity(channel));
}

typedef void (*PWMClusterSetter)(_PWMCluster_obj_t *self, uint8_t channel, mp_obj_t value);
typedef mp_obj_t (*PWMClusterGetter)(_PWMCluster_obj_t *self, uint8_t channel);

// The shared body of duty(), phase() and inverted(). A value of None reads one channel, and
// otherwise the value is written to one channel or to a list or tuple of them.
static mp_obj_t PWMCluster_access(_PWMCluster_obj_t *self, mp_obj_t channels, mp_obj_t value, bool load,
                                  PWMClusterGetter getter, PWMClusterSetter setter) {
    if(value == mp_const_none) {
        return getter(self, PWMCluster_channel_from_obj(self, channels));
    }

    if(mp_obj_is_int(channels)) {
        setter(self, PWMCluster_channel_from_obj(self, channels), value);
    }
    else {
        size_t length = 0;
        mp_obj_t *items = nullptr;
        mp_obj_get_array(channels, &length, &items);

        // Check every index first, so an out of range one leaves all the channels as they were
        for(size_t i = 0; i < length; i++) {
            PWMCluster_channel_from_obj(self, items[i]);
        }
        for(size_t i = 0; i < length; i++) {
            setter(self, (uint8_t)mp_obj_get_int(items[i]), value);
        }
    }

    if(load) {
        self->cluster->load_pwm();
    }
    return mp_const_none;
}

// Check if a frequency is in range and reachable at the current system clock
static bool PWMCluster_frequency_valid(float freq) {
    uint32_t period;
    uint32_t div256;
    return freq >= MIN_FREQUENCY && freq <= MAX_FREQUENCY && PWMCluster::calculate_pwm_factors(freq, period, div256);
}

// Set the wrap and divider for a frequency, rescaling every channel's level and offset to the
// new period. Returns false if the frequency is out of range or cannot be reached.
static bool PWMCluster_apply_frequency(_PWMCluster_obj_t *self, float freq) {
    uint32_t period;
    uint32_t div256;
    if(freq < MIN_FREQUENCY || freq > MAX_FREQUENCY || !PWMCluster::calculate_pwm_factors(freq, period, div256)) {
        return false;
    }
    self->frequency = freq;

    // Update the levels and offsets before setting the new wrap
    uint8_t channel_count = self->cluster->get_chan_count();
    for(uint8_t channel = 0; channel < channel_count; channel++) {
        self->cluster->set_chan_level(channel, (uint32_t)(self->duties[channel] * (float)period), false);
        self->cluster->set_chan_offset(channel, (uint32_t)(self->phases[channel] * (float)period), false);
    }
    self->cluster->set_wrap(period, true);

    // Apply the new divider after loading the new levels, to avoid a lockup condition
    self->cluster->set_clkdiv_int_frac((uint16_t)(div256 >> 8), (uint8_t)(div256 % 256));
    return true;
}


/***** Print *****/
void PWMCluster_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind) {
    (void)kind; //Unused input parameter
    _PWMCluster_obj_t *self = MP_OBJ_TO_PTR2(self_in, _PWMCluster_obj_t);
    mp_print_str(print, "PWMCluster(");

    mp_print_str(print, "channels = {");

    uint8_t channel_count = self->cluster->get_chan_count();
    for(uint8_t channel = 0; channel < channel_count; channel++) {
        mp_print_str(print, "\n\t{pin = ");
        mp_obj_print_helper(print, mp_obj_new_int(self->cluster->get_chan_pin(channel)), PRINT_REPR);
        mp_print_str(print, ", duty = ");
        mp_obj_print_helper(print, mp_obj_new_float(self->duties[channel]), PRINT_REPR);
        mp_print_str(print, ", phase = ");
        mp_obj_print_helper(print, mp_obj_new_float(self->phases[channel]), PRINT_REPR);
        mp_print_str(print, ", inverted = ");
        mp_obj_print_helper(print, mp_obj_new_bool(self->cluster->get_chan_polarity(channel)), PRINT_REPR);
        mp_print_str(print, "}");
        if(channel < channel_count - 1)
            mp_print_str(print, ", ");
    }
    if(channel_count > 0) {
        mp_print_str(print, "\n");
    }
    mp_print_str(print, "}, freq = ");
    mp_obj_print_helper(print, mp_obj_new_float(self->frequency), PRINT_REPR);

    mp_print_str(print, ")");
}


/***** Constructor *****/
mp_obj_t PWMCluster_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *all_args) {
    _PWMCluster_obj_t *self = nullptr;

    enum { ARG_pio, ARG_sm, ARG_pins, ARG_invert, ARG_freq, ARG_auto_phase };
    static const mp_arg_t allowed_args[] = {
        { MP_QSTR_pio, MP_ARG_REQUIRED | MP_ARG_INT },
        { MP_QSTR_sm, MP_ARG_REQUIRED | MP_ARG_INT },
        { MP_QSTR_pins, MP_ARG_REQUIRED | MP_ARG_OBJ },
        { MP_QSTR_invert, MP_ARG_BOOL, {.u_bool = false} },
        { MP_QSTR_freq, MP_ARG_OBJ, {.u_obj = mp_const_none} },
        { MP_QSTR_auto_phase, MP_ARG_BOOL, {.u_bool = true} },
    };

    // Parse args.
    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all_kw_array(n_args, n_kw, all_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    int pio_int = args[ARG_pio].u_int;
    if(pio_int < 0 || pio_int >= (int)NUM_PIOS) {
        mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("pio out of range. Expected 0 to %d"), (int)NUM_PIOS - 1);
    }
    PIO pio = pio_get_instance((uint)pio_int);

    int sm = args[ARG_sm].u_int;
    if(sm < 0 || sm >= (int)NUM_PIO_STATE_MACHINES) {
        mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("sm out of range. Expected 0 to %d"), (int)NUM_PIO_STATE_MACHINES - 1);
    }

    float freq = DEFAULT_FREQUENCY;
    if(args[ARG_freq].u_obj != mp_const_none) {
        freq = mp_obj_get_float(args[ARG_freq].u_obj);
        if(!PWMCluster_frequency_valid(freq)) {
            mp_raise_ValueError(MP_ERROR_TEXT("freq out of range. Expected 10Hz to 200KHz"));
        }
    }

    uint64_t pin_mask = 0;
    bool mask_provided = true;
    uint32_t pin_count = 0;
    uint8_t* pins = nullptr;

    // Determine what pins this cluster will use
    const mp_obj_t object = args[ARG_pins].u_obj;
    if(mp_obj_is_int(object)) {
        // Read whole, as a mask may name GPIOs above 31. A negative or oversized one raises
        mp_obj_int_to_bytes(object, sizeof(pin_mask), (byte *)&pin_mask, false, false, true);
        if((pin_mask >> NUM_BANK0_GPIOS) != 0) {
            mp_raise_msg_varg(&mp_type_ValueError, MP_ERROR_TEXT("pin mask names a pin out of range. Expected 0 to %d"), (int)NUM_BANK0_GPIOS - 1);
        }
    }
    else if(IS_PIN_OBJ(object)) {
        // A Pin or pin name is a cluster of one, a bare int being taken as a pin mask above
        pins = m_new(uint8_t, 1);
        pins[0] = (uint8_t)mp_hal_get_pin_obj(object);
        pin_count = 1;
        mask_provided = false;
    }
    else {
        size_t length = 0;
        mp_obj_t *items = nullptr;
        mp_obj_get_array(object, &length, &items);

        // Create and populate a local array of pins
        pin_count = length;
        pins = m_new(uint8_t, pin_count);
        for(size_t i = 0; i < pin_count; i++) {
            pins[i] = (uint8_t)mp_hal_get_pin_obj(items[i]);
        }
        mask_provided = false;
    }

    PWMCluster *cluster;
    if(mask_provided)
        cluster = m_new_class(PWMCluster, pio, sm, pin_mask);
    else
        cluster = m_new_class(PWMCluster, pio, sm, pins, pin_count);

    // Cleanup the pins array
    if(pins != nullptr)
        m_free(pins);

    uint8_t channel_count = cluster->get_chan_count();
    if(channel_count == 0) {
        m_del_class(PWMCluster, cluster);
        mp_raise_ValueError(MP_ERROR_TEXT("pins must name at least one pin"));
    }

    // One block holds the duties then the phases, all zero to start
    float *fractions = m_new0(float, channel_count * 2);

    if(!cluster->init()) {
        bool reachable = cluster->pins_reachable();
        bool available = cluster->pins_available();
        m_del_class(PWMCluster, cluster);
        m_free(fractions);
        if(!reachable) {
            mp_raise_ValueError(MP_ERROR_TEXT("the pins do not fit the 32 pin range this PIO can currently reach"));
        }
        if(!available) {
            mp_raise_ValueError(MP_ERROR_TEXT("the pins overlap a range already driven by another state machine on this PIO"));
        }
        mp_raise_msg(&mp_type_RuntimeError, MP_ERROR_TEXT("unable to allocate the hardware resources needed to initialise this PWMCluster. Try running `import gc` followed by `gc.collect()` before creating it"));
    }

    self = mp_obj_malloc_with_finaliser(_PWMCluster_obj_t, &PWMCluster_type);
    self->cluster = cluster;
    self->duties = fractions;
    self->phases = fractions + channel_count;

    // Stagger each channel's phase across the period
    if(args[ARG_auto_phase].u_bool) {
        for(uint8_t channel = 0; channel < channel_count; channel++) {
            self->phases[channel] = (float)channel / (float)channel_count;
        }
    }

    // Invert every channel before the levels are first loaded
    if(args[ARG_invert].u_bool) {
        for(uint8_t channel = 0; channel < channel_count; channel++) {
            self->cluster->set_chan_polarity(channel, true, false);
        }
    }

    PWMCluster_apply_frequency(self, freq);

    return MP_OBJ_FROM_PTR(self);
}


/***** Destructor ******/
mp_obj_t PWMCluster___del__(mp_obj_t self_in) {
    _PWMCluster_obj_t *self = MP_OBJ_TO_PTR2(self_in, _PWMCluster_obj_t);
    // Cleared, so a direct call and the collector's later one free the object only once
    if(self->cluster != nullptr) {
        m_del_class(PWMCluster, self->cluster);
        self->cluster = nullptr;
    }
    return mp_const_none;
}


/***** Methods *****/
extern mp_obj_t PWMCluster_count(mp_obj_t self_in) {
    _PWMCluster_obj_t *self = MP_OBJ_TO_PTR2(self_in, _PWMCluster_obj_t);
    return mp_obj_new_int(self->cluster->get_chan_count());
}

extern mp_obj_t PWMCluster_pin(mp_obj_t self_in, mp_obj_t channel_in) {
    _PWMCluster_obj_t *self = MP_OBJ_TO_PTR2(self_in, _PWMCluster_obj_t);
    return mp_obj_new_int(self->cluster->get_chan_pin(PWMCluster_channel_from_obj(self, channel_in)));
}

extern mp_obj_t PWMCluster_duty(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw_args) {
    enum { ARG_self, ARG_channel, ARG_duty, ARG_load };
    static const mp_arg_t allowed_args[] = {
        { MP_QSTR_, MP_ARG_REQUIRED | MP_ARG_OBJ },
        { MP_QSTR_channel, MP_ARG_REQUIRED | MP_ARG_OBJ },
        { MP_QSTR_duty, MP_ARG_OBJ, { .u_obj = mp_const_none }},
        { MP_QSTR_load, MP_ARG_BOOL, { .u_bool = true }},
    };

    // Parse args.
    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all(n_args, pos_args, kw_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    _PWMCluster_obj_t *self = MP_OBJ_TO_PTR2(args[ARG_self].u_obj, _PWMCluster_obj_t);
    return PWMCluster_access(self, args[ARG_channel].u_obj, args[ARG_duty].u_obj, args[ARG_load].u_bool,
                             PWMCluster_get_duty, PWMCluster_set_duty);
}

extern mp_obj_t PWMCluster_phase(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw_args) {
    enum { ARG_self, ARG_channel, ARG_phase, ARG_load };
    static const mp_arg_t allowed_args[] = {
        { MP_QSTR_, MP_ARG_REQUIRED | MP_ARG_OBJ },
        { MP_QSTR_channel, MP_ARG_REQUIRED | MP_ARG_OBJ },
        { MP_QSTR_phase, MP_ARG_OBJ, { .u_obj = mp_const_none }},
        { MP_QSTR_load, MP_ARG_BOOL, { .u_bool = true }},
    };

    // Parse args.
    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all(n_args, pos_args, kw_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    _PWMCluster_obj_t *self = MP_OBJ_TO_PTR2(args[ARG_self].u_obj, _PWMCluster_obj_t);
    return PWMCluster_access(self, args[ARG_channel].u_obj, args[ARG_phase].u_obj, args[ARG_load].u_bool,
                             PWMCluster_get_phase, PWMCluster_set_phase);
}

extern mp_obj_t PWMCluster_inverted(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw_args) {
    enum { ARG_self, ARG_channel, ARG_inverted, ARG_load };
    static const mp_arg_t allowed_args[] = {
        { MP_QSTR_, MP_ARG_REQUIRED | MP_ARG_OBJ },
        { MP_QSTR_channel, MP_ARG_REQUIRED | MP_ARG_OBJ },
        { MP_QSTR_inverted, MP_ARG_OBJ, { .u_obj = mp_const_none }},
        { MP_QSTR_load, MP_ARG_BOOL, { .u_bool = true }},
    };

    // Parse args.
    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all(n_args, pos_args, kw_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    _PWMCluster_obj_t *self = MP_OBJ_TO_PTR2(args[ARG_self].u_obj, _PWMCluster_obj_t);
    return PWMCluster_access(self, args[ARG_channel].u_obj, args[ARG_inverted].u_obj, args[ARG_load].u_bool,
                             PWMCluster_get_inverted, PWMCluster_set_inverted);
}

extern mp_obj_t PWMCluster_frequency(size_t n_args, const mp_obj_t *pos_args, mp_map_t *kw_args) {
    enum { ARG_self, ARG_freq };
    static const mp_arg_t allowed_args[] = {
        { MP_QSTR_, MP_ARG_REQUIRED | MP_ARG_OBJ },
        { MP_QSTR_freq, MP_ARG_OBJ, { .u_obj = mp_const_none }},
    };

    // Parse args.
    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all(n_args, pos_args, kw_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    _PWMCluster_obj_t *self = MP_OBJ_TO_PTR2(args[ARG_self].u_obj, _PWMCluster_obj_t);

    if(args[ARG_freq].u_obj == mp_const_none) {
        return mp_obj_new_float(self->frequency);
    }

    float freq = mp_obj_get_float(args[ARG_freq].u_obj);
    if(!PWMCluster_apply_frequency(self, freq)) {
        mp_raise_ValueError(MP_ERROR_TEXT("freq out of range. Expected 10Hz to 200KHz"));
    }
    return mp_const_none;
}

extern mp_obj_t PWMCluster_load(mp_obj_t self_in) {
    _PWMCluster_obj_t *self = MP_OBJ_TO_PTR2(self_in, _PWMCluster_obj_t);
    self->cluster->load_pwm();
    return mp_const_none;
}
}
