"""Vérifie les règles du relais : cd relais && python3 -m unittest"""
import os, sys, unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from relais import *


class Wire:
    def __init__(self): self.sent = []
    def sendto(self, data, addr): self.sent.append((data, addr))


class RelayTest(unittest.TestCase):
    def setUp(self):
        self.r = Relay()
        self.r.connection_made(Wire())

    def send(self, data, addr):
        self.r.transport.sent.clear()
        self.r.datagram_received(data, addr)
        return list(self.r.transport.sent)

    def hello(self, name, wanted=0, password=b"", ip=None):
        token = name.encode().ljust(16, b".")
        out = self.send(HEAD + bytes([HELLO]) + token + password.ljust(16, b"\0") + struct.pack("!I", wanted),
                        (ip or "1.0.0." + str(ord(name[0])), 5000))
        return struct.unpack("!BII", out[0][0][4:])

    def data(self, name, to, payload=b"salut"):
        token = name.encode().ljust(16, b".")
        return self.send(HEAD + bytes([DATA]) + token + struct.pack("!IHH", FAKE + to, 1, 33321) + payload, ("9.9.9.9", 1))

    def test_same_game_only(self):
        a, b = self.hello("a")[1], self.hello("b")[1]
        self.assertEqual(self.data("a", b), [])
        self.assertEqual(self.hello("b", a), (OK, b, a))
        out = self.data("a", b)
        self.assertEqual(out[0][0], HEAD + struct.pack("!BIHH", DATA, FAKE + a, 1, 33321) + b"salut")
        self.assertEqual(self.data("inconnu", a), [])

    def test_code_is_stable(self):
        self.assertEqual(self.hello("a")[1], Relay().new_code(b"a".ljust(16, b".")))

    def test_wrong_code_and_guessing(self):
        a = self.hello("a")[1]
        for i in range(MAX_WRONG_CODES):
            self.assertEqual(self.hello("b", 100000 if a != 100000 else 100001)[0], NO_SUCH_CODE)
        self.assertEqual(self.hello("b", a)[0], NO_SUCH_CODE)       # trop d'essais
        self.assertEqual(self.hello("c", a)[0], OK)

    def test_host_leaves(self):
        a, b, c = self.hello("a")[1], self.hello("b")[1], self.hello("c")[1]
        self.hello("b", a), self.hello("c", a)
        self.r.codes[a].seen -= GONE + 1
        self.r.forget_old()
        self.assertEqual(self.hello("b", a), (OK, b, a))
        self.assertTrue(self.data("b", c))

    def test_password(self):
        self.r = Relay("secret")
        self.r.connection_made(Wire())
        self.assertEqual(self.hello("a")[0], BAD_PASSWORD)
        self.assertEqual(self.hello("a", password=b"secret")[0], OK)

    def test_limits(self):
        for i in range(MAX_PER_ADDRESS):
            self.assertEqual(self.hello(f"{i}x", ip="7.7.7.7")[0], OK)
        self.assertEqual(self.hello("z", ip="7.7.7.7")[0], FULL)
        a, b = self.hello("a")[1], self.hello("b")[1]
        self.hello("b", a)
        self.assertLess(sum(bool(self.data("a", b, b"x" * 60000)) for _ in range(50)), 20)

    def test_noise(self):
        for junk in (b"", b"EP", b"EP\1\1", HEAD + b"\3" + b"x" * 5, b"x" * 100, HEAD + b"\1" + b"x" * 35):
            self.assertEqual(self.send(junk, ("8.8.8.8", 1)), [])


if __name__ == "__main__":
    unittest.main()
