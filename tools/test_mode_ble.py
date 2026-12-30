import unittest
from mode_ble import classify, START, END, SECTOR


class ModeTest(unittest.TestCase):
    def test_last_sector(self):
        seen = []
        def read(addr, n):
            self.assertEqual(n, 16)
            seen.append(addr)
            return b'\xff' * n
        self.assertEqual(classify(read, END-SECTOR, True), 'all FF')
        self.assertEqual(sorted(seen), list(range(END-SECTOR, END, 16)))

    def test_missed_by_sample(self):
        def read(addr, n):
            return bytes(n) if addr == START+96 else b'\xff' * n
        self.assertEqual(classify(read, START, False), 'sampled FF only')
        self.assertEqual(classify(read, START, True), 'contains data')

    def test_invalid(self):
        for addr in [START-1, START+1, END]:
            with self.assertRaises(ValueError):
                classify(None, addr, True)
        with self.assertRaises(IOError):
            classify(lambda a,n: b'', START, True)
