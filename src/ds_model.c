#include "ds_model.h"

#include "ds_base.h"
#include "ds_const.h"

#include <math.h>


double ds_model_calculate_field_strength(double D_beam_m, double E_pulse_J,
                                         double tau_pulse_s) {
    double c = DS_CONST_C_M_S;
    double eps0 = DS_CONST_EPS0_F_M;
    double A = D_beam_m * D_beam_m * DS_PI / 4.0;

    return sqrt(2 * E_pulse_J / (tau_pulse_s * A * c * eps0));
}

