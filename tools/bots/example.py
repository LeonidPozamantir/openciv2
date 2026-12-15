#!/usr/bin/env python3
"""An example bot for OpenCiv2 (docs/BOTS.md): plays the player's
civilization, simply.  Settlers found cities on open land; the other units
fortify in a city or explore; cities build a defender, then settlers; it
talks once with each civilization it meets; the game's questions get their
default answers, except a cease-fire or peace offered, which it accepts.

    CIV2_BOT="python3 tools/bots/example.py" build/OpenCiv2 --new

It uses tools/bots/civ2bot.py (the protocol's types and loop) and writes what
it does on its standard error (the game's).  Standard library only.
"""
import random

from civ2bot import (Ask, Bot, BuildUnit, FoundCity, Fortify, Move, Role, Talk,
                     answer_role)


class Example(Bot):
    def __init__(self):
        super().__init__()
        self.talked = set()             # the civilizations it has talked with
        self.rand = random.Random(1)    # (the same game, the same moves)

    def type_named(self, name):
        for t in self.hello['unit_types']:
            if t['name'] == name:
                return t['id']
        return None

    def on_question(self, q):
        self.log('question:', q.get('section'), q.get('ask'), '|', q.get('title'))
        if q.get('ask') in (Ask.CEASEFIRE, Ask.PEACE):
            return answer_role(q, Role.ACCEPT)
        return {}                       # the defaults

    def on_message(self, m):
        self.log('message:', ' '.join(m.get('text', []))[:100])

    def on_turn(self, turn):
        civ = turn['civ']
        cities = {(c['x'], c['y']): c for c in turn['cities']}
        squares = {(s[0], s[1]): s for s in turn['squares']}
        self.log('turn', turn['turn'], 'year', turn['year'], 'gold', civ['gold'],
                 'cities', len(turn['cities']), 'units', len(turn['units']))
        settle = [t['id'] for t in self.hello['unit_types'] if t['role'] == 5]
        for u in turn['units']:
            if u['orders'] != -1 or u['moves_left'] <= 0 or u.get('automated'):
                continue
            at = (u['x'], u['y'])
            if u['type'] in settle:
                near = any(abs(x - at[0]) + abs(y - at[1]) <= 4 for (x, y) in cities)
                if not near and squares.get(at, [0, 0, 10])[2] != 10:
                    if self.act(FoundCity(u['index']))['ok']:
                        cities[at] = {'x': at[0], 'y': at[1]}
                    continue
            elif at in cities:
                defenders = [v for v in turn['units'] if (v['x'], v['y']) == at and v['orders'] == 2]
                if not defenders:
                    self.act(Fortify(u['index']))
                    continue
            # explore: a step to a random land square next to it
            steps = [(at[0] + dx, at[1] + dy) for dx, dy in self.hello['directions']]
            land = [s for s in steps if s in squares and squares[s][2] != 10]
            if land:
                self.act(Move(u['index'], self.rand.choice(land)))
        for c in turn['cities']:
            here = [u for u in turn['units'] if (u['x'], u['y']) == (c['x'], c['y'])]
            want = None
            if not here:
                want = self.type_named('Phalanx') or self.type_named('Warriors')
            elif c['size'] >= 2 and c['building'].get('unit_type') not in settle:
                want = settle[0]
            if want is not None and c['building'].get('unit_type') != want:
                self.act(BuildUnit(c['index'], want))
        # talks, once, with each civilization met
        for other in turn['others']:
            if other['civ'] not in self.talked:
                self.talked.add(other['civ'])
                self.log('talks with the', other['name'])
                self.act(Talk(other['civ']))


if __name__ == '__main__':
    Example().run()
