// SOURCE src/auto/civ.cpp civ_improvement_upkeep
// SOURCE src/auto/city.cpp city_pay_improvement_upkeep
// SOURCE src/auto/city.cpp city_should_pay_improvement_upkeep
// The turn's upkeep decision and the game's actual payment functions, with
// small city and civilization data providers.
#include <cassert>
#include <cstdint>

using uint = unsigned int;
using u8 = uint8_t;
using i8 = int8_t;
using u16 = uint16_t;
using i32 = int32_t;
using iptr = intptr_t;
using HWND = void *;
struct POINT { int x, y; };
struct MSG;
struct RadioItem;
#ifndef __cdecl
#define __cdecl
#endif

#include "enums.h"

static struct {
    unsigned human_players;
    int multiplayer, difficulty;
} game;
#include "extras.h"

int plat_extras = 1;
uint64_t extras_rules;

static struct { int government, gold; } civs[8];
static struct { int owner; } cities[2];
static struct { u8 upkeep, cost; const char *name; } improvements[IMP_COUNT];
static struct { char enabled; int preq[2]; } advances[100];
static struct { int shield_rows; } city_calc;
static struct { int active; } autoplay;
static struct { int improvement_icon_sprites[IMP_COUNT]; } caption_close_button_sprite_block;
static const char *str_inhock = "in debt";
static bool buildings[2][IMP_COUNT];
static bool known[8][100], adam_smith[8];
static int notices;

static int civ_has_advance(int civ, int advance) { return known[civ][advance]; }
static int civ_has_wonder(int civ, int wonder) {
    assert(wonder == WONDER_ADAM_SMITH);
    return adam_smith[civ];
}
static int city_has_improvement(int city, int improvement) { return buildings[city][improvement]; }
static void city_set_improvement(int city, int improvement, int value) { buildings[city][improvement] = value != 0; }
static void text_set_label_arg(int, const char *) {}
static void text_set_number_arg(int, uint) {}
static void city_notify_dialog(const char *, int, int *) { ++notices; }

#include "production.inc"

static void reset() {
    game.human_players = 1u << 1;
    game.multiplayer = 0;
    game.difficulty = DIFF_PRINCE;
    plat_extras = 1;
    extras_rules = 0;
    civs[1].government = civs[2].government = GOV_MONARCHY;
    civs[1].gold = civs[2].gold = 100;
    cities[0].owner = 1;
    cities[1].owner = 2;
    buildings[0][IMP_LIBRARY] = buildings[1][IMP_LIBRARY] = true;
    improvements[IMP_LIBRARY].upkeep = 2;
    improvements[IMP_LIBRARY].cost = 8;
    city_calc.shield_rows = 10;
    advances[0x35].enabled = 1;
    notices = 0;
}

int main() {
    // Original behavior, with income credited to both players.
    reset();
    civs[1].gold += 20;
    civs[2].gold += 20;
    if (city_should_pay_improvement_upkeep(1)) city_pay_improvement_upkeep(0);
    if (city_should_pay_improvement_upkeep(2)) city_pay_improvement_upkeep(1);
    assert(civs[1].gold == 118 && civs[2].gold == 120);
    assert(!city_should_pay_improvement_upkeep(0));

    // The opt-in rule charges the AI, while human costs stay the same.
    reset();
    extras_rules = uint64_t(1) << X_AI_IMPROVEMENT_UPKEEP;
    civs[1].gold += 20;
    civs[2].gold += 20;
    if (city_should_pay_improvement_upkeep(1)) city_pay_improvement_upkeep(0);
    if (city_should_pay_improvement_upkeep(2)) city_pay_improvement_upkeep(1);
    assert(civs[1].gold == 118 && civs[2].gold == 118);
    assert(!city_should_pay_improvement_upkeep(0));

    // Network games and classic mode retain the original rules.
    game.multiplayer = 3;
    assert(city_should_pay_improvement_upkeep(1) && !city_should_pay_improvement_upkeep(2));
    game.multiplayer = 0;
    plat_extras = 0;
    assert(city_should_pay_improvement_upkeep(1) && !city_should_pay_improvement_upkeep(2));

    // Existing exemptions and automatic sales apply to AI cities too.
    plat_extras = 1;
    civs[2].government = GOV_ANARCHY;
    city_pay_improvement_upkeep(1);
    assert(civs[2].gold == 118);
    civs[2].government = GOV_MONARCHY;
    improvements[IMP_LIBRARY].upkeep = 1;
    adam_smith[2] = true;
    city_pay_improvement_upkeep(1);
    assert(civs[2].gold == 118);
    adam_smith[2] = false;
    improvements[IMP_LIBRARY].upkeep = 2;
    civs[2].gold = 1;
    autoplay.active = 1;
    city_pay_improvement_upkeep(1);
    assert(!buildings[1][IMP_LIBRARY] && civs[2].gold == 80 && notices == 0);
}
