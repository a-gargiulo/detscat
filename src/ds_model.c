#include "ds_model.h"

#include "ds_base.h"
#include "ds_const.h"

#include <math.h>


double ds_model_calculate_field_strength(double D_beam_mm,
                                              double E_pulse_mj,
                                              double tau_pulse_ns) {
    double c = DS_CONST_C_M_S;
    double eps0 = DS_CONST_EPS0_F_M;
    double D_beam_m = (D_beam_mm * DS_CONST_MM2M);
    double A = D_beam_m * D_beam_m * DS_PI / 4.0;
    double E_p = E_pulse_mj * DS_CONST_MJ2J;
    double tau_p = tau_pulse_ns * DS_CONST_NS2S;

    return sqrt(2 * E_p / (tau_p * A * c * eps0));
}

