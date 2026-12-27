#!/usr/bin/env python3
"""Relay for the online DS games (Dead Man's Ante, Last Stock). Needs only Python 3.

    python3 relay.py                 listens on UDP port 7777
    python3 relay.py --port 9000     another port
    python3 relay.py --delay 60 --jitter 20 --loss 5     pretend the internet is bad (for tests)

Players meet in rooms with a 4 letter code. The server only passes packets between the players of a room: it knows
nothing about the games, keeps nothing on disk and never answers with more bytes than it was sent.
"""
import argparse, heapq, random, secrets, socket, struct, time

HDR = struct.Struct('<4sBBBBI4s')  # magic, type, game, slot or mode, count or mask, token, room code
MAGIC = b'DSR1'
HELLO, WELCOME, ERROR, DATA, PING, BYE = range(1, 7)
JOIN, CREATE, QUICK, _, BACK = range(5)       # BACK + seat: I was in this room, open it again if you forgot it
E_NOROOM, E_FULL, E_BUSY, E_CLASH = 1, 2, 3, 4
LETTERS = 'ABCDEFGHJKLMNPQRSTUVWXYZ'
AWAY, GONE = 5.0, 600.0            # seconds of silence: shown as away / the seat is given up
MAX_ROOMS, MAX_PACKET = 2000, 1024


class Player:
    def __init__(self, token, addr, room, slot):
        self.token, self.addr, self.room, self.slot, self.seen, self.before = token, addr, room, slot, time.monotonic(), None


class Room:
    def __init__(self, code, game, size, public):
        self.code, self.game, self.size, self.public, self.players = code, game, size, public, {}


class Relay:
    def __init__(self, port, delay=0, jitter=0, loss=0, quiet=False):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(('0.0.0.0', port))
        self.delay, self.jitter, self.loss, self.quiet = delay / 1000, jitter / 1000, loss / 100, quiet
        self.rooms, self.tokens, self.queue, self.n = {}, {}, [], 0

    def log(self, *a):
        if not self.quiet: print(time.strftime('%H:%M:%S'), *a, flush=True)

    def send(self, addr, data):
        if self.loss and random.random() < self.loss: return
        if self.delay or self.jitter:
            self.n += 1
            heapq.heappush(self.queue, (time.monotonic() + self.delay + random.random() * self.jitter, self.n, addr, data))
        else: self.now(addr, data)

    def now(self, addr, data):
        try: self.sock.sendto(data, addr)
        except OSError: pass

    def drop(self, p, why):
        self.tokens.pop(p.token, None); p.room.players.pop(p.slot, None)
        self.log(f'{p.room.code}: player {p.slot + 1} {why}')
        if not p.room.players: self.rooms.pop(p.room.code, None); self.log(f'{p.room.code}: closed')

    def new_room(self, game, size, public):
        while True:
            code = ''.join(secrets.choice(LETTERS) for _ in range(4))
            if code not in self.rooms: break
        r = self.rooms[code] = Room(code, game, size, public)
        self.log(f'{code}: opened for game {game}, {size} players{", public" if public else ""}'); return r

    def hello(self, addr, game, mode, size, token, code):
        now = time.monotonic(); p = self.tokens.get(token)
        size = max(2, min(4, size)); code = code.decode('ascii', 'replace').upper(); seat = None
        if BACK <= mode < BACK + 4: mode, seat = JOIN, mode - BACK
        if p and (p.room.game != game or (mode == JOIN and p.room.code != code)): self.drop(p, 'changed rooms'); p = None
        if not p:
            room = None
            if mode == JOIN:
                room = self.rooms.get(code)
                if not room and seat is not None and len(self.rooms) < MAX_ROOMS and all(c in LETTERS for c in code) and len(code) == 4:
                    room = self.rooms[code] = Room(code, game, size, False); self.log(f'{code}: opened again')
                if not room or room.game != game: return self.error(addr, game, token, code, E_NOROOM)
            elif mode == QUICK:
                room = next((r for r in self.rooms.values() if r.public and r.game == game and len(r.players) < r.size
                             and any(now - q.seen < AWAY for q in r.players.values())), None)
            if not room:
                if len(self.rooms) >= MAX_ROOMS: return self.error(addr, game, token, code, E_BUSY)
                room = self.new_room(game, size, mode == QUICK)
            slot = seat if seat is not None and seat < room.size and seat not in room.players else next((i for i in range(room.size) if i not in room.players), None)
            if slot is None: return self.error(addr, game, token, code, E_FULL)
            p = self.tokens[token] = room.players[slot] = Player(token, addr, room, slot)
            self.log(f'{room.code}: player {slot + 1} joined')
        if addr != p.addr:  # a new address is normal (routers change them), going back and forth means two consoles with the same token
            if addr == p.before: self.log(f'{p.room.code}: two consoles with one token'); p.before = None; return self.error(addr, game, token, code, E_CLASH)
            p.before = p.addr
        p.addr, p.seen = addr, now
        mask = sum(1 << q.slot for q in p.room.players.values() if now - q.seen < AWAY)
        self.send(addr, HDR.pack(MAGIC, WELCOME, game, p.slot, mask, token, p.room.code.encode()))

    def error(self, addr, game, token, code, why):
        self.send(addr, HDR.pack(MAGIC, ERROR, game, why, 0, token, code.encode('ascii', 'replace')[:4]))

    def packet(self, data, addr):
        if len(data) < HDR.size: return
        magic, kind, game, arg, count, token, code = HDR.unpack_from(data)
        if magic != MAGIC: return
        if kind == HELLO: return self.hello(addr, game, arg, count, token, code)
        if kind == PING: return self.send(addr, data)
        p = self.tokens.get(token)
        if not p: return
        if kind == BYE: return self.drop(p, 'left')
        if kind == DATA:
            if addr == p.addr: p.seen = time.monotonic()
            out = HDR.pack(MAGIC, DATA, game, p.slot, 0, 0, p.room.code.encode()) + data[HDR.size:]
            for q in p.room.players.values():
                if q is not p and p.seen - q.seen < 30: self.send(q.addr, out)

    def run(self):
        self.log(f'listening on UDP port {self.sock.getsockname()[1]}'); sweep = 0
        while True:
            now = time.monotonic()
            while self.queue and self.queue[0][0] <= now: _, _, a, d = heapq.heappop(self.queue); self.now(a, d)
            if now > sweep:
                sweep = now + 5
                for p in [p for p in self.tokens.values() if now - p.seen > GONE]: self.drop(p, 'timed out')
            self.sock.settimeout(min(1, max(0.0005, self.queue[0][0] - now)) if self.queue else 1)
            try: data, addr = self.sock.recvfrom(MAX_PACKET)
            except (TimeoutError, BlockingIOError, ConnectionError): continue
            self.packet(data, addr)


if __name__ == '__main__':
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('--port', type=int, default=7777); a.add_argument('--delay', type=float, default=0, help='ms'); a.add_argument('--jitter', type=float, default=0, help='ms')
    a.add_argument('--loss', type=float, default=0, help='percent'); a.add_argument('--quiet', action='store_true')
    a = a.parse_args()
    try: Relay(a.port, a.delay, a.jitter, a.loss, a.quiet).run()
    except KeyboardInterrupt: pass
