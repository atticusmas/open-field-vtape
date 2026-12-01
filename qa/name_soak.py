#!/usr/bin/env python3 -I
"""name_soak.py SEED MINUTES > input.txt: a seeded key script for vtape 3's naming soak, in the unit's own gestures.
TE's tape list opened (shift + tape), its highlight moved (the second knob), NAME, then keybed keys typed (plain and
with shift), DELETE, << >>, both knobs of the entry turned, then OK or CANCEL; LOAD now and then; notes played in the
other modes between (the keybed must play there); a shot every few gestures. No REC: the soak is about names."""
import random, sys
seed = int(sys.argv[1]); minutes = float(sys.argv[2])
K = [39, 13, 40, 14, 41, 15, 42, 28, 32, 29, 22, 30, 31, 23, 48, 24, 49, 25, 50, 51, 26, 52, 27, 53]
r = random.Random(seed); t = 8000; out = []; shots = 0
def ev(s, dt=0):
    global t
    t += dt; out.append('%d %s' % (t, s))
def press(k, dt=250): ev('press %d' % k, dt)
def shot(name):
    global shots
    shots += 1; ev('shot %03d-%s' % (shots, name), 600)
end = minutes * 60000
while t < end:
    g = r.random()
    if g < 0.6:                                    # a naming
        ev('down 38', 400); ev('press 4', 100); ev('up 38', 200)
        ev('turn 1 %d' % r.choice([-8, -4, 4, 8, 0]), 600)
        press(6, 400); ev('turn 0 0', 1800)    # NAME, then wait for the entry to take keys
        for _ in range(r.randrange(1, 16)):
            a = r.random()
            if a < 0.65: press(r.choice(K), r.choice([120, 200, 350]))
            elif a < 0.8: ev('down 38', 150); press(r.choice(K), 100); ev('up 38', 120)
            elif a < 0.88: press(9, 200)
            elif a < 0.94: press(r.choice([36, 37]), 200)
            else: ev('turn %d %d' % (r.choice([0, 1]), r.choice([-8, -4, 4, 8])), 250)
        if shots % 3 == 0: shot('typed')
        press(6 if r.random() < 0.75 else 8, 400)
        if r.random() < 0.15: press(7, 600)           # LOAD now and then (T2 in the list)
        ev('turn 0 0', 1500)
    elif g < 0.85:                                 # notes in the synth and on the tape screen
        press(r.choice([2, 4]), 400)
        for _ in range(r.randrange(2, 8)): press(r.choice(K), r.choice([150, 300]))
    else:                                          # another mode, the list left open sometimes
        press(r.choice([2, 3, 4, 5]), 800)
    if r.random() < 0.08: shot('state')
shot('end')
print('\n'.join(out))
