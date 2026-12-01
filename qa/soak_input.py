#!/usr/bin/env python3 -I
"""soak_input.py SEED MINUTES [--end take|list|rest] [--tracks8] > input.txt

A seeded key script for vtape's soak, in the unit's own gestures: the tape played and stopped, takes on tracks 1 to 4
(and 5 to 8 with --tracks8: hold tape + T1..T4), TE's tape list opened (shift + tape), its highlight moved (the second
knob), LOAD on the row it lands on (a slot's tape or a library row), NEW now and then, DELETE now and then (the
question answered with the four track keys), the other modes visited. A shot every few gestures. --first: the script begins with NEW three times on the full unit. --end says what
stands right before the last shot (the run is ended a second after it, as a power cut): a take, the list open, or rest.
"""
import random, sys
seed = int(sys.argv[1]); minutes = float(sys.argv[2])
end = sys.argv[sys.argv.index('--end') + 1] if '--end' in sys.argv else 'rest'
t8 = '--tracks8' in sys.argv
r = random.Random(seed); t = 8000; out = []; shots = 0
def ev(s, dt=0):
    global t
    t += dt; out.append('%d %s' % (t, s))
def press(k, dt=300): ev('press %d' % k, dt)
def shot(name):
    global shots
    shots += 1; ev('shot %03d-%s' % (shots, name), 700)
def tape_mode(): press(4, 400)
def open_list():
    ev('down 38', 400); ev('press 4', 100); ev('up 38', 200)
def take(sec=None):
    tape_mode()
    k = r.randrange(4)
    if t8 and r.random() < 0.5: ev('down 4', 300); ev('press %d' % (6 + k), 150); ev('up 4', 150)
    else: press(6 + k, 300)
    key = r.choice([40, 41, 43, 45, 47])
    ev('down 33', 400); ev('down %d' % key, 300); ev('up %d' % key, int(1000 * (sec or r.uniform(1.0, 5.0)))); ev('up 33', 200); press(35, 300)
def play(sec=None):
    tape_mode(); press(34, 300); ev('press 35', int(1000 * (sec or r.uniform(2.0, 8.0))))
def rewind(): tape_mode(); press(35, 300); press(35, 200)      # STOP twice: to the tape's start
def bottom():      # the highlight to the last row (the free room's, when there is a library), then up onto a row of the library
    for _ in range(26): ev('turn 1 8', 180)
def load():
    open_list()
    if r.random() < 0.6:
        bottom()
        for _ in range(r.randrange(1, 5)): ev('turn 1 -8', 300)
    else:
        for _ in range(r.randrange(1, 6)): ev('turn 1 %d' % r.choice([8, 8, 8, -8, -8]), 350)
    shot('list'); press(7, 500); t_wait(1500); tape_mode()
def new(): open_list(); press(8, 500); t_wait(2500); tape_mode()
def delete():      # a row of the library (the row above the free room's), or now and then the slot's own row
    open_list()
    if r.random() < 0.8: bottom(); ev('turn 1 -8', 300)
    press(9, 500); shot('delete-ask')
    for k in (6, 7, 8, 9): ev('down %d' % k, 120)
    for k in (6, 7, 8, 9): ev('up %d' % k, 120)
    t_wait(1500); shot('deleted'); tape_mode()
def t_wait(ms):
    global t
    t += ms
def t8work():     # tracks 5 to 8 on purpose: a take there, an overdub over it from the start, a lift and a drop
    tape_mode(); k = r.randrange(4)
    ev('down 4', 300); ev('press %d' % (6 + k), 150); ev('up 4', 150)
    for _ in range(2):
        press(35, 300); press(35, 200)
        key = r.choice([39, 41, 13, 28, 32])
        ev('down 33', 400); ev('down %d' % key, 300); ev('up %d' % key, int(1000 * r.uniform(1.5, 3.5))); ev('up 33', 200); press(35, 300)
    press(35, 300); press(35, 200); press(34, 300); press(10, 1200); press(35, 600); press(11, 500); press(34, 600); press(35, 2500)
def modes():
    for k in r.sample([2, 3, 5], 2): press(k, 800)
    tape_mode()
tape_mode(); shot('start')
if '--first' in sys.argv:      # the stock path in: a full unit, NEW three times, a take on each
    for _ in range(3): new(); take(2.0)
    shot('three-new')
limit = int(minutes * 60000)
while t < limit:
    x = r.random()
    if t8 and r.random() < 0.15: t8work()
    elif x < 0.26: take()
    elif x < 0.52: play()
    elif x < 0.72: load()
    elif x < 0.82: new()
    elif x < 0.86: delete()
    elif x < 0.93: modes()
    else: rewind()
    if r.random() < 0.35: shot('s')
    t_wait(r.randrange(300, 2500))
if end == 'take': take(2.0); t += -200
elif end == 'list': open_list(); ev('turn 1 8', 300)
else: t_wait(4000)
shot('end')
print('\n'.join(out))
