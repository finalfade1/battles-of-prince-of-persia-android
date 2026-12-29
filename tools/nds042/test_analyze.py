import pathlib,tempfile,unittest
from analyze import read_trace,analyze
class Test(unittest.TestCase):
    def test_account_and_reject(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d)/'test.log'
            text='[nds042-meta] frames=2 workers=2 overflow=0\n'
            text+='[nds042-frame] 1 1000000 7000000 4000000 1 1000000 0 1 500000 0 1 300000 100000 1\n'
            text+='[nds042-frame] 2 10000000 18000000 4000000 1 3000000 500000 1 500000 0 1 500000 0 1\n'
            text+='[nds042-worker] 1 0 6000000 5000000 0 1\n[nds042-worker] 2 8000000 16000000 5000000 0 1\n'
            p.write_text(text)
            r,w=read_trace(p,[(6000,),(8000,)],2)
            self.assertAlmostEqual(r[0]['other_off_cpu'],.3)
            self.assertAlmostEqual(r[1]['worker_overlap_wall'],6)
            p.write_text(text.replace('workers=2 overflow=0','workers=2 overflow=1'))
            with self.assertRaises(ValueError):read_trace(p,[(6000,),(8000,)],2)
if __name__=='__main__':unittest.main()
