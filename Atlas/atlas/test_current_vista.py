"""Short tests use no chart files."""
from datetime import datetime,timezone
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib,json,unittest
from .current_vista import cycle,check

class VisibilityCycle(unittest.TestCase):
    def test_midnight(self):
        ref=int(datetime(2026,12,24,tzinfo=timezone.utc).timestamp())
        interval=28*86400
        self.assertEqual(cycle(ref-1),ref-interval)
        self.assertEqual(cycle(ref),ref)
        self.assertEqual(cycle(ref+interval-1),ref)
        self.assertEqual(cycle(ref+interval),ref+interval)

    def test_review(self):
        ref=cycle(1798110000)
        with TemporaryDirectory()as d:
            root=Path(d)
            info={'effective':ref,'expires':ref+28*86400}
            for name in ('baseline','cautious'):
                body=name.encode()
                (root/(name+'.npz')).write_bytes(body)
                info[name]=hashlib.sha256(body).hexdigest()
            (root/'cycle.json').write_text(json.dumps(info))
            self.assertEqual(check(root,ref+1),info)
            with self.assertRaises(RuntimeError):check(root,ref-1)
            with self.assertRaises(RuntimeError):check(root,ref+28*86400)
            (root/'cautious.npz').write_bytes(b'changed')
            with self.assertRaises(RuntimeError):check(root,ref+1)
if __name__=='__main__':unittest.main()
