///
/// @file kct_guition_rocket_simulation.h
///
/// @brief Hardware-independent vertical rocket flight simulation in SI units.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#pragma once

#include <stdbool.h>
#include <stdint.h>

/// @brief Fixed integration step and bounded real-time catch-up policy.
enum
{
    KCT_ROCKET_STEP_MICROSECONDS = 20000,
    KCT_ROCKET_TIME_SCALE = 8,
    KCT_ROCKET_MAX_ELAPSED_MICROSECONDS = 250000,
    KCT_ROCKET_WIDTH = 480,
    KCT_ROCKET_HEIGHT = 272
};

typedef enum
{
    KCT_ROCKET_EMPTY,
    KCT_ROCKET_FUELING,
    KCT_ROCKET_READY,
    KCT_ROCKET_COUNTDOWN,
    KCT_ROCKET_POWERED,
    KCT_ROCKET_COAST,
    KCT_ROCKET_DESCENT,
    KCT_ROCKET_IMPACT
} kct_guition_rocket_phase;

typedef enum
{
    KCT_ROCKET_FUEL,
    KCT_ROCKET_FIRE,
    KCT_ROCKET_BOOST,
    KCT_ROCKET_RESET
} kct_guition_rocket_command;

/// @brief Fictional vehicle state; all physical quantities use SI units.
/// @note Acceleration is signed coordinate acceleration, not felt g-load.
typedef struct
{
    kct_guition_rocket_phase phase;
    bool boost_armed;
    bool boost_active;
    bool boost_separated;
    double main_propellant_kg;
    double boost_propellant_kg;
    double altitude_m;
    double velocity_mps;
    double acceleration_mps2;
    double thrust_n;
    double main_thrust_n;
    double boost_thrust_n;
    double mass_kg;
    double dynamic_pressure_pa;
    double maximum_dynamic_pressure_pa;
    double maximum_altitude_m;
    double mission_seconds;
    double boost_separation_seconds;
    double countdown_seconds;
    uint64_t last_microseconds;
    uint64_t remainder_microseconds;
} kct_guition_rocket_simulation;

/// @brief Reset to an empty vehicle on the launch pad.
void kct_guition_rocket_simulation_initialize(kct_guition_rocket_simulation *simulation,
    uint64_t now_microseconds);

/// @brief Apply one legal control action; return false for an invalid phase.
bool kct_guition_rocket_simulation_command(kct_guition_rocket_simulation *simulation,
    kct_guition_rocket_command command);

/// @brief Advance fixed 20 ms simulated steps from a monotonic real-time clock.
/// @note Eight times real time; stalls beyond 250 ms are intentionally discarded.
void kct_guition_rocket_simulation_advance(kct_guition_rocket_simulation *simulation,
    uint64_t now_microseconds);

/// @brief Integrate exactly one fixed simulation step (also used by native tests).
void kct_guition_rocket_simulation_step(kct_guition_rocket_simulation *simulation);

/// @brief Approximate atmospheric density, kg/m^3, at altitude in metres.
double kct_guition_rocket_density(double altitude_m);

/// @brief Gravitational acceleration magnitude in m/s^2 at altitude in metres.
double kct_guition_rocket_gravity(double altitude_m);

/// @brief Percentage of simulated main propellant capacity, rounded to 0..100.
unsigned int kct_guition_rocket_main_percent(const kct_guition_rocket_simulation *simulation);
/// @brief Percentage of simulated auxiliary propellant capacity, rounded to 0..100.
unsigned int kct_guition_rocket_boost_percent(const kct_guition_rocket_simulation *simulation);

// End of file.
