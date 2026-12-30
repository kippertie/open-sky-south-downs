"""Small launchable-layout fixture. Force ZIP64 offsets without a large allocation."""
from pathlib import Path
import hashlib,stat,os,subprocess,sys,tempfile,unittest,zipfile
from unittest.mock import patch
from .archive import pack,files
from sky.Tools.Bundle import copy

class ArchiveTests(unittest.TestCase):
    def test_recovery(self):
        with tempfile.TemporaryDirectory() as d:
            top=Path(d)
            root=top/'Open Sky Atlas.app'
            exe=root/'Contents/MacOS/SouthDowns'
            exe.parent.mkdir(parents=True)
            exe.write_bytes(b'Executable');exe.chmod(0o755)
            src=root/'Contents/Resources'
            src.mkdir()
            (src/'Tŷ bach.txt').write_bytes(b'scenery '*200)
            (src/'1_2.pan').write_bytes(os.urandom(32768))
            dest=top/'App.zip'
            with patch.object(zipfile,'ZIP64_LIMIT',512):
                sha=pack(root,dest)
            self.assertEqual(sha,hashlib.sha256(dest.read_bytes()).hexdigest())
            with self.assertRaises(FileExistsError):pack(root,dest)
            with zipfile.ZipFile(dest)as z:
                self.assertEqual(set(z.namelist()),set(dict(files(root))))
                for k,p in files(root):
                    self.assertEqual(z.read(k),p.read_bytes())
                    self.assertEqual(z.getinfo(k).external_attr>>16,p.stat().st_mode)
            if sys.platform=='darwin':
                subprocess.run(['ditto','-x','-k',dest,top/'unzip'],check=True)
                for k,p in files(root):
                    back=top/'unzip'/k
                    self.assertEqual(back.read_bytes(),p.read_bytes())
                    self.assertEqual(os.access(back,os.X_OK),p==exe)
            b=top/'independent'
            copy(exe,b)
            self.assertFalse(b.samefile(exe))
            b.write_bytes(b'changed')
            self.assertEqual(exe.read_bytes(),b'Executable')

    def test_reject(self):
        with tempfile.TemporaryDirectory() as d:
            t=Path(d)
            for name in ('old.skychart','x.igc','volumes.tsv','UK-AIP.zip','EG_AIP_DS_20990101.XML'):
                folder=t/name.replace('.','-');folder.mkdir()
                (folder/name).write_bytes(b'bad')
                with self.assertRaises(ValueError):pack(folder,t/'bad.zip')
                self.assertFalse((t/'bad.zip').exists())
            root=t/'links';root.mkdir()
            (root/'private').symlink_to(t)
            with self.assertRaises(ValueError):pack(root,t/'bad.zip')
if __name__=='__main__':unittest.main()
