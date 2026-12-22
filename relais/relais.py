#!/usr/bin/env python3
"""Relais pour jouer à Empires entre potes avec un code de partie.

Un seul port, en UDP et en TCP. Aucune dépendance : Python 3.9 ou plus.
    python3 relais.py [--port 33330] [--mot-de-passe SECRET]

Chaque joueur a un code à six chiffres. Le relais ne fait suivre un paquet qu'entre deux joueurs de
la même partie, et n'envoie jamais rien à une adresse qui ne lui a pas parlé avec une identité.

Messages UDP, tous précédés de b"EP", version (1), type :
  1 bonjour   identité 16, mot de passe 16, code voulu 4 (0 = aucun)    joueur -> relais
  2 réponse   état 1, mon code 4, ma partie 4                           relais -> joueur
  3 paquet    identité 16, vers 4, port source 2, port visé 2, données  joueur -> relais
    paquet    de 4, port source 2, port visé 2, données                 relais -> joueur
  4 fichier   de 4, numéro 8 : un joueur attend une connexion TCP       relais -> joueur
Connexions TCP, même en-tête : 1 ouvrir (identité, vers 4, zéros 4), 2 répondre (identité, numéro 8).
Le relais envoie l'octet 1 des deux côtés quand elles sont reliées, puis fait suivre les données.
"""
import argparse, asyncio, hashlib, hmac, logging, os, struct, time

VERSION = 1
HEAD = b"EP" + bytes([VERSION])
HELLO, WELCOME, DATA, STREAM = 1, 2, 3, 4
OPEN, ANSWER = 1, 2
OK, NO_SUCH_CODE, BAD_PASSWORD, FULL, OTHER_VERSION = range(5)
CODE_MIN, CODES = 100000, 900000
FAKE = 0xF0000000                 # adresse fictive d'un joueur : 240.0.0.0 + son code
GONE = 90                         # secondes sans nouvelles avant d'oublier un joueur
MAX_PLAYERS, MAX_PER_ADDRESS = 500, 16
MAX_WRONG_CODES = 10              # par adresse et par minute
MAX_RATE = 512 * 1024             # octets par seconde et par joueur
MAX_STREAMS = 32
STREAM_WAIT = 15

log = logging.getLogger("relais")


class Player:
    def __init__(self, token, code, addr):
        self.token, self.code, self.room, self.addr = token, code, code, addr
        self.seen = time.monotonic()
        self.credit, self.credit_at = MAX_RATE, self.seen


class Relay(asyncio.DatagramProtocol):
    def __init__(self, password=""):
        self.password = password.encode()[:16].ljust(16, b"\0")
        self.players, self.codes = {}, {}       # par identité, par code
        self.wrong = {}                         # adresse -> [début, nombre]
        self.waiting, self.streams = {}, 0      # numéro -> (joueur visé, future)
        self.transport = None

    def connection_made(self, transport):
        self.transport = transport

    # ---- joueurs ----
    def new_code(self, token):
        """Toujours le même code pour la même identité, sauf s'il est déjà pris."""
        n = int.from_bytes(hashlib.sha256(token).digest()[:8], "big")
        while CODE_MIN + n % CODES in self.codes:
            n += 1
        return CODE_MIN + n % CODES

    def guessing_too_much(self, ip, failed=False):
        now = time.monotonic()
        entry = self.wrong.get(ip)
        if not entry or now - entry[0] > 60:
            if not failed:
                return False
            entry = self.wrong[ip] = [now, 0]
        entry[1] += failed
        return entry[1] >= MAX_WRONG_CODES

    def forget_old(self):
        now = time.monotonic()
        for p in [p for p in self.players.values() if now - p.seen > GONE]:
            del self.players[p.token], self.codes[p.code]
            log.info("départ du joueur %d", p.code)
        for ip in [ip for ip, e in self.wrong.items() if now - e[0] > 60]:
            del self.wrong[ip]

    def hello(self, body, addr):
        token, password, wanted = body[:16], body[16:32], struct.unpack("!I", body[32:])[0]
        if not hmac.compare_digest(password, self.password):
            return BAD_PASSWORD, 0, 0
        p = self.players.get(token)
        if not p:
            if (len(self.players) >= MAX_PLAYERS
                    or sum(q.addr[0] == addr[0] for q in self.players.values()) >= MAX_PER_ADDRESS):
                return FULL, 0, 0
            p = Player(token, self.new_code(token), addr)
            self.players[token] = self.codes[p.code] = p
            log.info("arrivée du joueur %d (%d en ligne)", p.code, len(self.players))
        p.addr, p.seen = addr, time.monotonic()
        status = OK
        if wanted and wanted not in (p.code, p.room):
            if self.guessing_too_much(addr[0]):
                status = NO_SUCH_CODE
            elif wanted in self.codes:
                room = self.codes[wanted].room
                if room != p.room:
                    p.room = room
                    log.info("le joueur %d rejoint la partie %d", p.code, room)
            else:
                self.guessing_too_much(addr[0], failed=True)
                status = NO_SUCH_CODE
        return status, p.code, p.room

    def friend(self, player, ip):
        """Le joueur à cette adresse fictive, s'il est dans la même partie."""
        other = self.codes.get(ip - FAKE)
        return other if other and other.room == player.room else None

    # ---- UDP ----
    def datagram_received(self, data, addr):
        if len(data) < 4 or data[:2] != b"EP":
            return
        kind, body = data[3], data[4:]
        if data[2] != VERSION:
            if len(data) >= 40:               # jamais plus gros que la demande
                self.transport.sendto(b"EP" + data[2:3] + struct.pack("!BBII", WELCOME, OTHER_VERSION, 0, 0), addr)
        elif kind == HELLO and len(body) == 36:
            self.transport.sendto(HEAD + struct.pack("!BBII", WELCOME, *self.hello(body, addr)), addr)
        elif kind == DATA and len(body) >= 24:
            p = self.players.get(body[:16])
            if not p:
                return
            now = time.monotonic()
            p.addr, p.seen = addr, now
            p.credit = min(MAX_RATE, p.credit + (now - p.credit_at) * MAX_RATE)
            p.credit_at = now
            other = self.friend(p, struct.unpack("!I", body[16:20])[0])
            if other and p.credit >= len(data):
                p.credit -= len(data)
                self.transport.sendto(HEAD + struct.pack("!BI", DATA, FAKE + p.code) + body[20:], other.addr)

    # ---- TCP ----
    async def connected(self, reader, writer):
        number = None
        counted = False
        try:
            head = await asyncio.wait_for(reader.readexactly(28), 10)
            p = self.players.get(head[4:20])
            if head[:3] != HEAD or not p:
                return
            if head[3] == ANSWER:
                target, future = self.waiting.get(head[20:28], (None, None))
                if target is p and not future.done():
                    done = asyncio.get_running_loop().create_future()
                    future.set_result((reader, writer, done))
                    await done
                return
            other = self.friend(p, struct.unpack("!I", head[20:24])[0])
            if head[3] != OPEN or not other or self.streams >= MAX_STREAMS:
                return
            self.streams += 1
            counted = True
            number, future = os.urandom(8), asyncio.get_running_loop().create_future()
            self.waiting[number] = other, future
            call = HEAD + struct.pack("!BI", STREAM, FAKE + p.code) + number
            for _ in range(STREAM_WAIT * 2):      # l'appel est en UDP : on le répète
                self.transport.sendto(call, other.addr)
                if (await asyncio.wait([future], timeout=0.5))[0]:
                    break
            else:
                return
            reader2, writer2, done = future.result()
            try:
                writer.write(b"\1")
                writer2.write(b"\1")
                log.info("fichier entre %d et %d", p.code, other.code)
                await asyncio.gather(copy(reader, writer2), copy(reader2, writer))
            finally:
                if not done.done():
                    done.set_result(None)
        except (asyncio.IncompleteReadError, asyncio.TimeoutError, OSError):
            pass
        finally:
            self.waiting.pop(number, None)
            self.streams -= counted
            writer.close()


async def copy(reader, writer):
    while data := await reader.read(65536):
        writer.write(data)
        await writer.drain()
    if writer.can_write_eof():
        writer.write_eof()


async def main():
    a = argparse.ArgumentParser(description="Relais pour jouer à Empires entre potes")
    a.add_argument("--port", type=int, default=int(os.environ.get("PORT", 33330)))
    a.add_argument("--mot-de-passe", default=os.environ.get("MOT_DE_PASSE", ""))
    a = a.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s")
    relay = Relay(a.mot_de_passe)
    await asyncio.get_running_loop().create_datagram_endpoint(lambda: relay, ("0.0.0.0", a.port))
    server = await asyncio.start_server(relay.connected, "0.0.0.0", a.port)
    log.info("relais prêt sur le port %d (UDP et TCP)%s", a.port, ", avec mot de passe" if a.mot_de_passe else "")
    async with server:
        while True:
            await asyncio.sleep(15)
            relay.forget_old()


if __name__ == "__main__":
    asyncio.run(main())
