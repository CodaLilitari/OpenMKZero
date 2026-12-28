"""Original fixtures for the optional cartridge bank and candidate scoring."""
from array import array
from pathlib import Path
import struct
import sys
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import packs
import soundbank


class Codec(unittest.TestCase):
    def setUp(self):
        self.book = bytearray(struct.pack(">II",2,8)+bytes(256))

    def test_nibbles_and_scale(self):
        frame = bytes.fromhex("10 10 2f 00 00 80 70 00 00")
        self.assertEqual(list(soundbank.decode(self.book,frame)),
                         [2,0,4,-2,0,0,0,0,-16,0,14,0,0,0,0,0])

    def test_prediction_history_across_vectors_and_frames(self):
        # Predictor three accumulates each signed residual from the preceding sample.
        struct.pack_into(">8h",self.book,8+32*3+16,*([2048]*8))
        frame = b"\x03"+b"\x11"*8
        self.assertEqual(list(soundbank.decode(self.book,frame*2)),list(range(1,33)))
        self.assertEqual(list(soundbank.decode(self.book,b"\xc3"+b"\x77"*8)),
                         [28672]+[32767]*15)
        self.assertEqual(list(soundbank.decode(self.book,b"\xc3"+b"\x88"*8)),[-32768]*16)

    def test_reject_malformed(self):
        for data in (b"",bytes(8),b"\xd0"+bytes(8),b"\x08"+bytes(8)):
            with self.assertRaises(ValueError):
                soundbank.decode(self.book,data)
        with self.assertRaises(ValueError):
            soundbank.decode(self.book[:-1],bytes(9))
        with self.assertRaises(ValueError):
            soundbank.Bank(bytes(100),packs.SPEC["sounds"]["cartridge"])
        self.assertNotEqual(packs.key("sounds",False),packs.key("sounds",True))


class Selection(unittest.TestCase):
    def setUp(self):
        self.rules = packs.SPEC["sounds"]["cartridge"]
        self.lead = 4*self.rules["lead"]
        # Four bursts and four quiet stretches. The paired version adds
        # sub-sample detail, leaving all disc phases intact.
        self.dense = array("f")
        self.high = array("f")
        for i in range(4096):
            v = (4000 if i%1024<512 else 100)*(-1 if i%16<8 else 1)
            self.dense.append(v)
            self.high.append(v/10)
        self.original = array("h",[0])*self.lead+array("h",map(int,self.dense))
        for i in range(1,4096,2):
            self.dense[i] += self.high[i]
        self.wave = array("h",[1])*2048

    def resample(self, wave, num, den, capacity):
        self.assertEqual((num,den,capacity),(2,1,4096))
        return self.dense,self.high

    def choose(self, gain=1):
        return soundbank.select(self.original.tobytes(),gain,self.wave,2,1,self,self.rules)

    def test_crossfade_and_length(self):
        data,info = self.choose()
        self.assertEqual(info["source"],"cartridge")
        result = array("h",data)
        self.assertEqual(len(self.original),len(result))
        self.assertEqual(result[:self.lead+1],self.original[:self.lead+1])
        self.assertEqual(result[-1],self.original[-1])
        self.assertNotEqual(result,self.original)

    def test_keep_disc(self):
        def kept(reason, gain=1):
            data,info = self.choose(gain)
            self.assertEqual((info["source"],info["reason"]),("disc",reason))
            self.assertEqual(data,self.original.tobytes())
        kept("level",.5)
        self.original[0]=1
        kept("headroom or onset")
        self.original[0]=0
        self.wave[0]=-32768
        kept("headroom or onset")
        self.wave[0]=0
        self.high=array("f",[1200])*4096
        kept("band")
        self.high=array("f",[0])*4096
        kept("band")
        self.dense.reverse()
        kept("waveform")
        self.wave=self.wave[:1024]
        kept("timing")


if __name__ == "__main__":
    unittest.main()
