///
/// @file kct_guition_rocket_simulation.c
///
/// @brief Fixed-step educational rocket ascent, propulsion, drag and gravity.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <math.h>
#include <string.h>

#include "kct_guition_rocket_simulation.h"

// Fictional vehicle constants, not a specification for building a rocket.
static const double dry_mass_kg = 10000.0;
static const double boost_dry_mass_kg = 2500.0;
static const double main_capacity_kg = 40000.0;
static const double boost_capacity_kg = 10000.0;
static const double main_nominal_thrust_n = 900000.0;
static const double boost_nominal_thrust_n = 450000.0;
static const double standard_gravity = 9.80665;
static const double earth_radius_m = 6371000.0;
static const double main_specific_impulse_s = 300.0;
static const double boost_specific_impulse_s = 270.0;
static const double drag_area_m2 = 7.0;
static const double drag_coefficient = 0.4;
static const double step_seconds = KCT_ROCKET_STEP_MICROSECONDS / 1000000.0;

/// @brief Calculate current attached mass without counting a discarded booster.
static double kct_guition_rocket_mass(const kct_guition_rocket_simulation *simulation)
{
    return dry_mass_kg + simulation->main_propellant_kg +
        (simulation->boost_separated ? 0.0 : boost_dry_mass_kg + simulation->boost_propellant_kg);
}

/// @brief Log-linear interpolation of U.S. Standard Atmosphere 1976 density samples.
/// @details Geometric altitude, 5 km spacing, kg/m^3, from PDAS Table 1. Above
/// 150 km a small exponential tail avoids extrapolating a full thermosphere model.
double kct_guition_rocket_density(double altitude_m)
{
    static const double density[] =
    {
        1.2250, 7.3643e-1, 4.1351e-1, 1.9476e-1, 8.8910e-2,
        4.0084e-2, 1.8410e-2, 8.4634e-3, 3.9957e-3, 1.9663e-3,
        1.0269e-3, 5.6810e-4, 3.0968e-4, 1.6321e-4, 8.2829e-5,
        3.9921e-5, 1.8458e-5, 8.2195e-6, 3.4400e-6, 1.3873e-6,
        5.6044e-7, 2.3325e-7, 9.6734e-8, 4.2794e-8, 2.2199e-8,
        1.2918e-8, 8.1494e-9, 5.4647e-9, 3.8313e-9, 2.7805e-9,
        2.0752e-9
    };

    if(altitude_m >= 150000.0)
    {
        return density[30] * exp(-(altitude_m - 150000.0) / 20000.0);
    }

    const double interval = fmax(0.0, altitude_m) / 5000.0;
    const unsigned int lower = (unsigned int)interval;
    const double fraction = interval - lower;

    return density[lower] * pow(density[lower + 1u] / density[lower], fraction);
}

double kct_guition_rocket_gravity(double altitude_m)
{
    const double ratio = earth_radius_m / (earth_radius_m + fmax(0.0, altitude_m));

    return standard_gravity * ratio * ratio;
}

unsigned int kct_guition_rocket_main_percent(const kct_guition_rocket_simulation *simulation)
{
    return (unsigned int)lround(100.0 * simulation->main_propellant_kg / main_capacity_kg);
}

unsigned int kct_guition_rocket_boost_percent(const kct_guition_rocket_simulation *simulation)
{
    return (unsigned int)lround(100.0 * simulation->boost_propellant_kg / boost_capacity_kg);
}

void kct_guition_rocket_simulation_initialize(kct_guition_rocket_simulation *simulation,
    uint64_t now_microseconds)
{
    memset(simulation, 0, sizeof(*simulation));
    simulation->phase = KCT_ROCKET_EMPTY;
    simulation->mass_kg = kct_guition_rocket_mass(simulation);
    simulation->last_microseconds = now_microseconds;
}

bool kct_guition_rocket_simulation_command(kct_guition_rocket_simulation *simulation,
    kct_guition_rocket_command command)
{
    switch(command)
    {
        case KCT_ROCKET_FUEL:
            if(simulation->phase == KCT_ROCKET_EMPTY)
            {
                simulation->phase = KCT_ROCKET_FUELING;
                return true;
            }

            break;

        case KCT_ROCKET_FIRE:
            if(simulation->phase == KCT_ROCKET_READY)
            {
                simulation->phase = KCT_ROCKET_COUNTDOWN;
                simulation->countdown_seconds = 3.0;

                return true;
            }

            if(simulation->phase == KCT_ROCKET_COUNTDOWN)
            {
                simulation->phase = KCT_ROCKET_READY;
                simulation->countdown_seconds = 0.0;

                return true;
            }
            break;

        case KCT_ROCKET_BOOST:
            if(simulation->phase == KCT_ROCKET_READY || simulation->phase == KCT_ROCKET_COUNTDOWN)
            {
                simulation->boost_armed = !simulation->boost_armed;
                return true;
            }

            if(simulation->phase == KCT_ROCKET_POWERED && !simulation->boost_active &&
                !simulation->boost_separated && simulation->boost_propellant_kg > 0.0)
            {
                simulation->boost_active = true;
                simulation->boost_armed = true;

                return true;
            }
            break;

        case KCT_ROCKET_RESET:
            kct_guition_rocket_simulation_initialize(simulation, simulation->last_microseconds);

            return true;

        default:
            break;
    }

    return false;
}

/// @brief Consume no more than the remaining propellant and return mean step thrust.
static double kct_guition_rocket_burn(double *propellant_kg, double thrust_n,
    double specific_impulse_s)
{
    const double effective_exhaust_velocity = specific_impulse_s * standard_gravity;
    const double requested_kg = thrust_n * step_seconds / effective_exhaust_velocity;
    const double consumed_kg = fmin(*propellant_kg, requested_kg);
    *propellant_kg = fmax(0.0, *propellant_kg - consumed_kg);

    return consumed_kg * effective_exhaust_velocity / step_seconds;
}

void kct_guition_rocket_simulation_step(kct_guition_rocket_simulation *simulation)
{
    if(simulation->phase == KCT_ROCKET_FUELING)
    {
        // Visualised loading of abstract propellant, not a real fueling procedure.
        simulation->main_propellant_kg = fmin(main_capacity_kg,
            simulation->main_propellant_kg + main_capacity_kg * step_seconds / 24.0);
        simulation->boost_propellant_kg = fmin(boost_capacity_kg,
            simulation->boost_propellant_kg + boost_capacity_kg * step_seconds / 24.0);

        if(simulation->main_propellant_kg >= main_capacity_kg &&
            simulation->boost_propellant_kg >= boost_capacity_kg)
        {
            simulation->phase = KCT_ROCKET_READY;
        }

        simulation->mass_kg = kct_guition_rocket_mass(simulation);

        return;
    }

    if(simulation->phase == KCT_ROCKET_COUNTDOWN)
    {
        simulation->countdown_seconds = fmax(0.0, simulation->countdown_seconds - step_seconds /
            KCT_ROCKET_TIME_SCALE);
        if(simulation->countdown_seconds <= 1e-9)
        {
            simulation->countdown_seconds = 0.0;
            simulation->phase = KCT_ROCKET_POWERED;
            simulation->boost_active = simulation->boost_armed;
        }

        return;
    }

    if(simulation->phase != KCT_ROCKET_POWERED && simulation->phase != KCT_ROCKET_COAST &&
        simulation->phase != KCT_ROCKET_DESCENT)
    {
        return;
    }

    const double mass_before = simulation->mass_kg;
    simulation->main_thrust_n = 0.0;
    simulation->boost_thrust_n = 0.0;
    if(simulation->phase == KCT_ROCKET_POWERED)
    {
        simulation->main_thrust_n = kct_guition_rocket_burn(&simulation->main_propellant_kg,
            main_nominal_thrust_n, main_specific_impulse_s);

        if(simulation->boost_active)
        {
            simulation->boost_thrust_n = kct_guition_rocket_burn(&simulation->boost_propellant_kg,
                boost_nominal_thrust_n, boost_specific_impulse_s);
        }
    }

    simulation->thrust_n = simulation->main_thrust_n + simulation->boost_thrust_n;
    simulation->mass_kg = kct_guition_rocket_mass(simulation);
    const double mean_mass = (mass_before + simulation->mass_kg) * 0.5;
    const double density = kct_guition_rocket_density(simulation->altitude_m);
    const double velocity = simulation->velocity_mps;
    const double drag = 0.5 * density * drag_coefficient * drag_area_m2 * velocity * fabs(velocity);
    simulation->acceleration_mps2 = (simulation->thrust_n - drag) / mean_mass -
        kct_guition_rocket_gravity(simulation->altitude_m);
    simulation->velocity_mps += simulation->acceleration_mps2 * step_seconds;
    simulation->altitude_m += (velocity + simulation->velocity_mps) * 0.5 * step_seconds;
    simulation->mission_seconds += step_seconds;

    // Separation is an instantaneous mass change after the final powered step,
    // without an artificial velocity impulse. An unused booster stays attached.
    if(simulation->boost_active && simulation->boost_propellant_kg == 0.0)
    {
        simulation->boost_active = false;
        simulation->boost_armed = false;
        simulation->boost_separated = true;
        simulation->boost_separation_seconds = simulation->mission_seconds;
        simulation->mass_kg = kct_guition_rocket_mass(simulation);
    }

    if(simulation->phase == KCT_ROCKET_POWERED && simulation->main_propellant_kg == 0.0 &&
        !simulation->boost_active)
    {
        simulation->phase = KCT_ROCKET_COAST;
    }

    if(simulation->phase == KCT_ROCKET_COAST && simulation->velocity_mps <= 0.0)
    {
        simulation->phase = KCT_ROCKET_DESCENT;
    }

    if(simulation->altitude_m <= 0.0 && simulation->velocity_mps < 0.0)
    {
        // The terminal state preserves impact speed, not a claimed safe landing.
        simulation->altitude_m = 0.0;
        simulation->phase = KCT_ROCKET_IMPACT;
        simulation->thrust_n = 0.0;
        simulation->main_thrust_n = 0.0;
        simulation->boost_thrust_n = 0.0;
        simulation->boost_active = false;
        simulation->boost_armed = false;
    }

    simulation->dynamic_pressure_pa = 0.5 * kct_guition_rocket_density(simulation->altitude_m) *
        simulation->velocity_mps * simulation->velocity_mps;
    simulation->maximum_dynamic_pressure_pa = fmax(simulation->maximum_dynamic_pressure_pa,
        simulation->dynamic_pressure_pa);
    simulation->maximum_altitude_m = fmax(simulation->maximum_altitude_m, simulation->altitude_m);
}

void kct_guition_rocket_simulation_advance(kct_guition_rocket_simulation *simulation,
    uint64_t now_microseconds)
{
    if(now_microseconds < simulation->last_microseconds)
    {
        simulation->last_microseconds = now_microseconds;
        simulation->remainder_microseconds = 0u;

        return;
    }

    uint64_t elapsed = now_microseconds - simulation->last_microseconds;
    simulation->last_microseconds = now_microseconds;
    if(elapsed > KCT_ROCKET_MAX_ELAPSED_MICROSECONDS)
    {
        elapsed = KCT_ROCKET_MAX_ELAPSED_MICROSECONDS;
    }

    simulation->remainder_microseconds += elapsed * KCT_ROCKET_TIME_SCALE;
    while(simulation->remainder_microseconds >= KCT_ROCKET_STEP_MICROSECONDS)
    {
        simulation->remainder_microseconds -= KCT_ROCKET_STEP_MICROSECONDS;
        kct_guition_rocket_simulation_step(simulation);
    }
}

// End of file.
