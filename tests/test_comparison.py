"""The comparison report is local, content-checked and bound to one set of packs."""
from array import array
import base64
import io
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import wave
import zlib

sys.dont_write_bytecode = True
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import audition
import compare
import library
import packs
import work


class Report(unittest.TestCase):
    def test_report_generation_and_invalidation(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder).resolve()
            out = root/"checks/enhanced"
            report = out/"compare.html"
            pointers = root/"assets/packs"
            for kind in packs.KINDS:
                work.save(pointers/(kind+".json"),dict(key=kind))
            example = {"test":"</script><script>alert(0)</script>"}
            text = compare.document(example)
            self.assertNotIn(example["test"],text)
            self.assertEqual(json.loads(text.split('type="application/json">')[1].split("</script>")[0]),example)
            self.assertIn("default-src 'none'",text)
            self.assertNotIn("@REPORT@",text)
            work.atomic(report,text)
            work.save(out/"compare.json",dict(version=library.VERSION,packs=library.pack_fingerprints(root),
                                                sha256=work.sha(report)))
            self.assertTrue(library.comparison(root))
            work.atomic(report,"changed")
            self.assertFalse(library.comparison(root))
            work.atomic(report,text)
            work.save(pointers/"sounds.json",dict(key="another source"))
            self.assertFalse(library.comparison(root))

    def test_atlas_read(self):
        with tempfile.TemporaryDirectory() as folder:
            atlas = Path(folder)/"a.txp"
            rgb = bytes(range(32))
            data = zlib.compress(rgb)
            head = struct.pack("<8sII",b"MKZTEX01",16+len(data),1)
            row = struct.pack("<QHHIII",1234,4,2,16,len(data),zlib.crc32(rgb))
            atlas.write_bytes(head+data+row)
            self.assertEqual(compare.tile(atlas,"4d2",4,2),rgb)
            for key,w in [("abcd",4),("4d2",5)]:
                with self.assertRaises(ValueError):
                    compare.tile(atlas,key,w,2)
            atlas.write_bytes(head+data+row[:-4]+bytes(4))
            with self.assertRaisesRegex(ValueError,"checksum"):
                compare.tile(atlas,"4d2",4,2)

    def test_listening_copy(self):
        a = array("h",[1200,-1200])*2048
        b = array("h",[600,-600])*2048
        samples = base64.b64decode(audition.pair(a,b),validate=True)
        with wave.open(io.BytesIO(samples),"rb") as w:
            self.assertEqual(w.getparams()[:4],(1,2,44100,2*len(a)+19845+8820))
            pcm = array("h",w.readframes(w.getnframes()))
        self.assertEqual(pcm[4410:4410+len(a)],b)
        self.assertEqual(pcm[-4410-len(a):-4410],b)
        self.assertFalse(any(pcm[4410+len(a):-4410-len(a)]))
        for invalid in (a,b[:-1],array("h",[0])*len(a),array("h",[32767])*len(a)):
            with self.assertRaises(ValueError):
                audition.pair(a,invalid)


if __name__ == "__main__":
    unittest.main()
