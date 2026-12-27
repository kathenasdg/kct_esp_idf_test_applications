///
/// @file kct_guition_rocket_simulation_test.c
///
/// @brief Native tests for rocket state transitions, SI physics and time integration.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later
///

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "kct_guition_rocket_simulation.h"

static void kct_unit_test_check(bool condition, const char *message)
{
    if(!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(EXIT_FAILURE);
    }
}

static void kct_guition_rocket_test_ready(kct_guition_rocket_simulation *simulation)
{
    kct_guition_rocket_simulation_initialize(simulation, 0u);
    kct_unit_test_check(!kct_guition_rocket_simulation_command(simulation, KCT_ROCKET_FIRE),
        "empty vehicle cannot fire");
    kct_unit_test_check(kct_guition_rocket_simulation_command(simulation, KCT_ROCKET_FUEL), "fuel command accepted");
    kct_unit_test_check(!kct_guition_rocket_simulation_command(simulation, KCT_ROCKET_BOOST),
        "cannot arm while fueling");

    for(unsigned int index = 0u; index < 1250u && simulation->phase != KCT_ROCKET_READY; index++)
    {
        kct_guition_rocket_simulation_step(simulation);
    }

    kct_unit_test_check(simulation->phase == KCT_ROCKET_READY && kct_guition_rocket_main_percent(simulation) == 100u &&
            kct_guition_rocket_boost_percent(simulation) == 100u,
        "tanks fill and stop");
    kct_unit_test_check(simulation->mass_kg == 62500.0 && simulation->altitude_m == 0.0 &&
            simulation->mission_seconds == 0.0,
        "fuel mass counted but vehicle remains on pad");
}

static void kct_guition_rocket_test_ignite(kct_guition_rocket_simulation *simulation, bool boost)
{
    kct_guition_rocket_test_ready(simulation);

    if(boost)
    {
        kct_unit_test_check(kct_guition_rocket_simulation_command(simulation, KCT_ROCKET_BOOST), "arm optional boost");
        kct_unit_test_check(simulation->boost_armed && !simulation->boost_active, "arming is not firing");
    }

    kct_unit_test_check(kct_guition_rocket_simulation_command(simulation, KCT_ROCKET_FIRE), "countdown starts");
    kct_unit_test_check(kct_guition_rocket_simulation_command(simulation, KCT_ROCKET_FIRE),
        "countdown can be cancelled");
    kct_unit_test_check(simulation->phase == KCT_ROCKET_READY && simulation->thrust_n == 0.0,
        "cancellation returns safely to ready");
    kct_unit_test_check(kct_guition_rocket_simulation_command(simulation, KCT_ROCKET_FIRE), "countdown restarts");

    for(unsigned int index = 0u; index < 1200u; index++)
    {
        kct_guition_rocket_simulation_step(simulation);
    }

    kct_unit_test_check(simulation->phase == KCT_ROCKET_POWERED && simulation->boost_active == boost,
        "three real seconds of countdown lead to ignition");
    kct_unit_test_check(simulation->mission_seconds == 0.0, "mission clock starts on flight");
}

static double kct_guition_rocket_test_flight(bool boost, bool delayed_boost)
{
    kct_guition_rocket_simulation simulation;
    kct_guition_rocket_test_ignite(&simulation, boost);
    const double initial_mass = simulation.mass_kg;
    kct_guition_rocket_simulation_step(&simulation);
    const double expected_main = 900000.0 * 0.02 / (300.0 * 9.80665);
    const double expected_boost = boost ? 450000.0 * 0.02 / (270.0 * 9.80665) : 0.0;
    kct_unit_test_check(fabs(initial_mass - simulation.mass_kg - expected_main - expected_boost) < 1e-7,
        "propellant depletion agrees with specific impulse relation");
    const double expected_thrust = boost ? 1350000.0 : 900000.0;
    const double expected_acceleration = expected_thrust / ((initial_mass + simulation.mass_kg) * 0.5) - 9.80665;
    kct_unit_test_check(fabs(simulation.acceleration_mps2 - expected_acceleration) < 1e-9,
        "initial acceleration matches Newton's law with negligible drag");
    kct_unit_test_check(simulation.altitude_m > 0.0 && simulation.velocity_mps > 0.0, "vehicle lifts off");
    bool saw_separation = false;
    bool saw_coast = false;
    bool saw_descent = false;
    bool engaged = false;

    for(unsigned int index = 0u; index < 100000u && simulation.phase != KCT_ROCKET_IMPACT; index++)
    {
        if(delayed_boost && !engaged && simulation.mission_seconds >= 10.0)
        {
            kct_unit_test_check(kct_guition_rocket_simulation_command(&simulation, KCT_ROCKET_BOOST),
                "delayed boost accepted during powered ascent");
            engaged = true;
            kct_unit_test_check(!kct_guition_rocket_simulation_command(&simulation, KCT_ROCKET_BOOST),
                "cannot fire booster twice");
        }

        const double previous_mass = simulation.mass_kg;
        const double previous_velocity = simulation.velocity_mps;
        const bool separated_before = simulation.boost_separated;
        kct_guition_rocket_simulation_step(&simulation);
        kct_unit_test_check(isfinite(simulation.altitude_m) && isfinite(simulation.velocity_mps) &&
                isfinite(simulation.acceleration_mps2) && simulation.altitude_m >= 0.0 &&
                simulation.main_propellant_kg >= 0.0 && simulation.boost_propellant_kg >= 0.0 &&
                simulation.mass_kg > 0.0 && simulation.mass_kg <= previous_mass + 1e-8,
            "finite state, positive mass, nonnegative fuel and altitude");

        if(!separated_before && simulation.boost_separated)
        {
            saw_separation = true;
            kct_unit_test_check(simulation.boost_propellant_kg == 0.0 && !simulation.boost_active &&
                    previous_mass - simulation.mass_kg >= 2500.0 &&
                    simulation.boost_separation_seconds == simulation.mission_seconds &&
                    fabs(simulation.velocity_mps - previous_velocity - simulation.acceleration_mps2 * 0.02) < 1e-9,
                "booster jettisons dry mass without artificial velocity impulse");
        }

        if(simulation.phase == KCT_ROCKET_COAST)
        {
            saw_coast = true;
        }

        if(simulation.phase == KCT_ROCKET_DESCENT)
        {
            saw_descent = true;
        }
    }

    kct_unit_test_check(saw_coast && saw_descent && simulation.phase == KCT_ROCKET_IMPACT &&
            simulation.velocity_mps < 0.0 && simulation.altitude_m == 0.0 && simulation.thrust_n == 0.0,
        "complete powered ascent, coast, descent and ground impact");
    kct_unit_test_check(saw_separation == (boost || delayed_boost), "expected booster separation");
    kct_unit_test_check(simulation.maximum_dynamic_pressure_pa > 0.0 && simulation.maximum_altitude_m > 1000.0,
        "peak telemetry recorded");
    const double maximum_altitude = simulation.maximum_altitude_m;
    printf("%s: peak %.2f km, peak q %.2f kPa, flight %.1f s\n",
        boost             ? "Boost at launch" :
            delayed_boost ? "Delayed boost" :
                            "Main only",
        maximum_altitude / 1000.0, simulation.maximum_dynamic_pressure_pa / 1000.0, simulation.mission_seconds);
    kct_unit_test_check(kct_guition_rocket_simulation_command(&simulation, KCT_ROCKET_RESET), "reset");
    kct_unit_test_check(simulation.phase == KCT_ROCKET_EMPTY && simulation.maximum_altitude_m == 0.0 &&
            simulation.mission_seconds == 0.0 && simulation.mass_kg == 12500.0 && !simulation.boost_separated,
        "reset clears mission and reattaches booster");
    return maximum_altitude;
}

static void kct_guition_rocket_test_clock(void)
{
    kct_guition_rocket_simulation first;
    kct_guition_rocket_simulation second;
    kct_guition_rocket_simulation_initialize(&first, 1000u);
    kct_guition_rocket_simulation_initialize(&second, 1000u);
    kct_unit_test_check(kct_guition_rocket_simulation_command(&first, KCT_ROCKET_FUEL), "first fuels");
    kct_unit_test_check(kct_guition_rocket_simulation_command(&second, KCT_ROCKET_FUEL), "second fuels");

    for(uint64_t index = 1u; index <= 100u; index++)
    {
        kct_guition_rocket_simulation_advance(&first, 1000u + index * 10000u);
    }

    for(uint64_t index = 1u; index <= 10u; index++)
    {
        kct_guition_rocket_simulation_advance(&second, 1000u + index * 100000u);
    }

    kct_unit_test_check(first.main_propellant_kg == second.main_propellant_kg &&
            first.remainder_microseconds == second.remainder_microseconds,
        "independent of frame cadence");
    kct_guition_rocket_simulation_advance(&first, 2001000u);
    kct_guition_rocket_simulation_advance(&second, 1251000u);
    kct_unit_test_check(first.main_propellant_kg == second.main_propellant_kg, "bounded catch-up");
    const double mass = first.mass_kg;
    kct_guition_rocket_simulation_advance(&first, 0u);
    kct_unit_test_check(first.mass_kg == mass && first.remainder_microseconds == 0u, "clock rollback is harmless");
}

int main(void)
{
    kct_unit_test_check(fabs(kct_guition_rocket_density(0.0) - 1.225) < 1e-12 &&
            kct_guition_rocket_density(10000.0) < kct_guition_rocket_density(0.0) &&
            kct_guition_rocket_density(100000.0) < 0.0001,
        "density decreases with altitude");
    kct_unit_test_check(fabs(kct_guition_rocket_density(10000.0) - 0.41351) < 1e-9 &&
            fabs(kct_guition_rocket_density(50000.0) - 0.0010269) < 1e-12 &&
            fabs(kct_guition_rocket_density(100000.0) - 5.6044e-7) < 1e-15 &&
            kct_guition_rocket_density(150001.0) < kct_guition_rocket_density(150000.0),
        "standard atmosphere reference samples and upper-altitude tail");
    kct_unit_test_check(fabs(kct_guition_rocket_gravity(0.0) - 9.80665) < 1e-12 &&
            kct_guition_rocket_gravity(100000.0) < 9.80665,
        "inverse square gravity");
    const double main_only = kct_guition_rocket_test_flight(false, false);
    const double boosted = kct_guition_rocket_test_flight(true, false);
    const double delayed = kct_guition_rocket_test_flight(false, true);
    kct_unit_test_check(boosted > main_only && delayed > main_only, "boost improves peak altitude");
    kct_guition_rocket_test_clock();

    puts("PASS: rocket state, gravity, atmosphere, impulse, staging, telemetry and fixed-step clock.");

    return EXIT_SUCCESS;
}

// End of file.
