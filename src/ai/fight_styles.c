// How the computer riders fight, by the fight_id of their profile. Tables only (.data 0x800A24F0 - 0x800A345C).
#include "common.h"
#include "ai/racer.h"

// The lines of a style:
//   id, target_time, decide_delay_min and max, attack_delay_min and max
//   main_chance, main_range, main_side, near_chance, near_range, near_side
//   close_range, close_in, behind_chance, usual_chance
//   gang_chance by g_gang_relation, player_chance, cpu_chance, react_delay
//   grudges against the racer: bumped, attacked, hit, knocked_out, ever_bumped, ever_attacked, ever_hit, knockouts
//   against its gang: attacked, hit, knocked_out, ever_attacked, ever_hit, knockouts
//   special_progress, special_chance, win_taunt_chance, taunt_delay, taunt_chance, taunt_gap
FightStyle g_fight_styles[21] = {
    // racers of level 1
    {
        16, 1.0f, 10.0f, 15.0f, 2.0f, 3.0f,
        1.0f, 20.0f, 1.0f, 1.0f, 15.0f, 1.0f,
        0.3f, 0.0f, 0.5f, 1.0f,
        {0.2f, 0.7f, 0.2f, 0.7f, 0.5f, 0.7f, 1.0f, 1.0f}, 0.4f, 1.0f, 1.5f,
        0.0f, 0.1f, 0.8f, 0.8f, 0.0f, 0.0f, 0.5f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // racers of level 1
    {
        15, 1.0f, 10.0f, 15.0f, 1.5f, 3.0f,
        1.0f, 30.0f, 0.9f, 1.0f, 30.0f, 1.0f,
        0.3f, 0.0f, 0.5f, 1.0f,
        {0.2f, 0.7f, 0.2f, 0.7f, 0.5f, 0.7f, 1.0f, 1.0f}, 0.5f, 1.0f, 1.0f,
        0.0f, 0.2f, 0.8f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // racers of level 1
    {
        17, 1.0f, 10.0f, 15.0f, 2.0f, 3.0f,
        1.0f, 10.0f, 0.7f, 1.0f, 5.0f, 0.7f,
        0.3f, 0.0f, 0.5f, 1.0f,
        {0.2f, 0.7f, 0.2f, 0.7f, 0.5f, 0.7f, 1.0f, 1.0f}, 0.3f, 1.0f, 2.0f,
        0.0f, 0.1f, 0.8f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // cops of level 1
    {
        14, 1.0f, 10.0f, 15.0f, 1.5f, 3.0f,
        1.0f, 10.0f, 0.9f, 1.0f, 15.0f, 3.0f,
        0.3f, 0.0f, 1.0f, 1.0f,
        {0.0f, 2.0f, 0.0f, 2.0f, 0.0f, 2.0f, 0.0f, 2.0f}, 1.0f, 1.0f, 2.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // racers of level 2
    {
        30, 1.0f, 10.0f, 15.0f, 0.8f, 1.5f,
        1.0f, 20.0f, 1.0f, 1.0f, 15.0f, 0.7f,
        0.3f, 0.0f, 0.8f, 1.0f,
        {0.15f, 0.7f, 0.2f, 0.7f, 0.5f, 0.7f, 1.0f, 1.0f}, 0.8f, 1.0f, 1.0f,
        0.1f, 0.5f, 0.5f, 0.8f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // racers of level 2
    {
        29, 1.0f, 10.0f, 15.0f, 0.65f, 1.25f,
        1.0f, 40.0f, 0.9f, 1.0f, 35.0f, 2.0f,
        0.3f, 0.0f, 0.8f, 1.0f,
        {0.15f, 0.7f, 0.2f, 0.7f, 0.5f, 0.7f, 1.0f, 1.0f}, 0.8f, 1.0f, 0.7f,
        0.2f, 1.0f, 1.0f, 1.0f, 0.2f, 0.2f, 0.5f, 0.8f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.85f, 0.1f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // UNUSED: style 31 (no profile has this id)
    {
        31, 1.0f, 10.0f, 15.0f, 0.8f, 1.5f,
        1.0f, 20.0f, 0.9f, 1.0f, 15.0f, 0.7f,
        0.3f, 0.0f, 0.8f, 1.0f,
        {0.05f, 0.4f, 0.1f, 0.4f, 0.3f, 0.4f, 1.0f, 1.0f}, 0.3f, 1.0f, 1.0f,
        0.0f, 0.3f, 0.4f, 0.7f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // cops of level 2
    {
        28, 1.0f, 5.0f, 10.0f, 0.75f, 1.25f,
        1.0f, 10.0f, 0.9f, 1.0f, 15.0f, 3.0f,
        0.3f, 0.0f, 1.0f, 1.0f,
        {0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f}, 1.0f, 1.0f, 0.7f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // racers of level 3
    {
        41, 0.75f, 10.0f, 15.0f, 0.3f, 0.5f,
        1.0f, 20.0f, 0.9f, 1.0f, 15.0f, 0.7f,
        0.3f, 0.0f, 0.8f, 1.0f,
        {0.1f, 0.8f, 0.15f, 0.8f, 0.4f, 0.8f, 1.0f, 1.0f}, 1.0f, 0.8f, 0.5f,
        0.0f, 0.2f, 0.5f, 0.8f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.9f, 0.05f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // racers of level 3
    {
        40, 0.75f, 10.0f, 15.0f, 0.2f, 0.4f,
        1.0f, 40.0f, 0.9f, 1.0f, 35.0f, 2.0f,
        0.3f, 0.0f, 0.8f, 1.0f,
        {0.1f, 0.7f, 0.15f, 0.7f, 0.4f, 0.7f, 1.0f, 1.0f}, 1.0f, 0.8f, 0.2f,
        0.0f, 0.2f, 1.0f, 1.5f, 0.2f, 0.2f, 0.5f, 0.8f,
        0.5f, 0.5f, 1.0f, 0.0f, 0.0f, 0.0f,
        0.9f, 0.05f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // UNUSED: style 42 (no profile has this id)
    {
        42, 0.75f, 10.0f, 15.0f, 0.3f, 0.5f,
        1.0f, 10.0f, 0.9f, 1.0f, 15.0f, 3.0f,
        0.3f, 0.0f, 0.8f, 1.0f,
        {0.1f, 0.7f, 0.1f, 0.7f, 0.4f, 0.7f, 1.0f, 1.0f}, 1.0f, 0.8f, 0.2f,
        0.0f, 0.2f, 0.5f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.9f, 0.03f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // cops of level 3
    {
        39, 0.75f, 5.0f, 10.0f, 0.2f, 0.4f,
        1.0f, 10.0f, 0.9f, 1.0f, 15.0f, 3.0f,
        0.3f, 0.0f, 1.0f, 1.0f,
        {0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f}, 1.0f, 1.0f, 0.3f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // racers of level 4
    {
        52, 0.5f, 10.0f, 15.0f, 0.1f, 0.3f,
        1.0f, 30.0f, 0.9f, 1.0f, 25.0f, 0.4f,
        0.5f, 2.0f, 0.65f, 1.0f,
        {0.09f, 0.9f, 0.15f, 0.9f, 0.3f, 0.9f, 1.0f, 1.0f}, 1.0f, 0.7f, 0.5f,
        0.0f, 0.1f, 0.4f, 0.0f, 0.0f, 0.0f, 0.4f, 1.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.85f, 0.7f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // racers of level 4
    {
        51, 0.5f, 10.0f, 15.0f, 0.0f, 0.2f,
        1.0f, 40.0f, 0.8f, 1.0f, 35.0f, 2.0f,
        0.5f, 2.0f, 0.65f, 1.0f,
        {0.0f, 0.9f, 0.05f, 0.9f, 0.3f, 0.9f, 1.0f, 1.0f}, 1.0f, 0.7f, 0.4f,
        0.0f, 0.1f, 0.5f, 0.0f, 0.0f, 0.1f, 0.5f, 1.0f,
        0.5f, 0.5f, 1.0f, 0.0f, 0.0f, 0.0f,
        0.85f, 0.09f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // UNUSED: style 53 (no profile has this id)
    {
        53, 0.5f, 5.0f, 10.0f, 0.1f, 0.3f,
        1.0f, 10.0f, 0.9f, 1.0f, 15.0f, 3.0f,
        0.3f, 1.0f, 0.65f, 1.0f,
        {0.0f, 0.8f, 0.05f, 0.8f, 0.1f, 0.8f, 1.0f, 1.0f}, 0.9f, 0.6f, 0.2f,
        0.0f, 0.1f, 0.6f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.85f, 0.05f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // cops of level 4
    {
        50, 0.5f, 10.0f, 15.0f, 0.0f, 0.2f,
        1.0f, 10.0f, 0.9f, 1.0f, 15.0f, 3.0f,
        0.4f, 2.0f, 1.0f, 1.0f,
        {0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f}, 1.0f, 1.0f, 0.25f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // racers of level 5 and the scooter race
    {
        63, 0.5f, 10.0f, 15.0f, 0.0f, 0.0f,
        1.0f, 30.0f, 0.8f, 1.0f, 25.0f, 0.4f,
        0.4f, 2.0f, 0.5f, 1.0f,
        {0.08f, 1.0f, 0.15f, 1.0f, 0.4f, 1.0f, 1.0f, 1.0f}, 1.0f, 0.5f, 0.5f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f, 0.6f, 1.0f,
        0.1f, 0.2f, 0.4f, 0.0f, 0.0f, 0.0f,
        0.9f, 0.07f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // racers of level 5 and the scooter and insanity races
    {
        62, 0.5f, 10.0f, 15.0f, 0.0f, 0.0f,
        1.0f, 40.0f, 0.7f, 1.0f, 35.0f, 0.4f,
        0.4f, 2.0f, 0.5f, 1.0f,
        {0.0f, 1.0f, 0.05f, 1.0f, 0.5f, 1.0f, 1.0f, 1.0f}, 1.0f, 0.5f, 0.2f,
        0.0f, 0.3f, 0.5f, 0.0f, 0.0f, 0.2f, 0.5f, 1.0f,
        0.0f, 0.0f, 0.0f, 0.2f, 0.7f, 1.0f,
        0.9f, 0.09f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // UNUSED: style 64 (no profile has this id)
    {
        64, 0.5f, 10.0f, 15.0f, 0.0f, 0.0f,
        1.0f, 30.0f, 0.8f, 1.0f, 25.0f, 0.7f,
        0.4f, 2.0f, 0.5f, 1.0f,
        {0.0f, 0.8f, 0.0f, 0.8f, 0.3f, 0.8f, 1.0f, 1.0f}, 1.0f, 1.0f, 0.5f,
        0.0f, 0.2f, 0.3f, 0.0f, 0.1f, 0.1f, 0.3f, 1.0f,
        0.2f, 0.3f, 0.5f, 0.0f, 0.0f, 0.0f,
        0.9f, 0.05f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // cops of level 5 and the scooter and insanity races
    {
        61, 0.5f, 5.0f, 10.0f, 0.0f, 0.0f,
        1.0f, 10.0f, 0.9f, 1.0f, 15.0f, 3.0f,
        0.5f, 5.0f, 1.0f, 1.0f,
        {0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f}, 1.0f, 1.0f, 0.1f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.1f, 15.0f, 0.1f, 2.0f,
    },
    // UNUSED: style 65 (no profile has this id); its numbers were probably meant one member further on (target_time
    // left out)
    {65, 10.0f, 15.0f, 0.0f, 1.0f},
};
