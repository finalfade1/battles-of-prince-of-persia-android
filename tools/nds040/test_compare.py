import copy,json,pathlib,sys,tempfile,unittest
sys.path.insert(0,str(pathlib.Path(__file__).parent))
from compare import parse,compare
class Test(unittest.TestCase):
    def setUp(self):
        self.root=pathlib.Path(sys.argv[1]).resolve()
        self.plan={"device":"Synthetic","workload":"Independent artificial frame counter","settings":"same",
                   "same_checkpoint_and_input_sequence":True,"no_lifecycle_or_state_actions":True,
                   **{v:{"log":v+".log","start_ms":1000,"end_ms":13000,"thermal_start":0,"thermal_end":0} for v in ("control","candidate")}}
    def test_good(self):
        r=compare(self.plan,self.root)
        self.assertEqual(r["decision"],"PROMISING_ONE_PAIR")
        self.assertEqual(r["control"]["session_tail_underruns"],1)
        self.assertGreater(r["control"]["core_p95_ms"],r["candidate"]["core_p95_ms"])
    def test_mismatch(self):
        p=copy.deepcopy(self.plan);p["candidate"]["thermal_end"]=2
        with self.assertRaises(ValueError):compare(p,self.root)
    def test_truncated(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d)/"bad.log";p.write_text("\n".join((self.root/"control.log").read_text().splitlines()[:-1]))
            with self.assertRaises(ValueError):parse(p)
    def test_corrupt_count(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d)/"bad.log";p.write_text((self.root/"control.log").read_text().replace("seq=1 ","seq=4 ",1))
            with self.assertRaises(ValueError):parse(p)
    def test_hold_audio(self):
        with tempfile.TemporaryDirectory() as d:
            root=pathlib.Path(d)
            (root/"control.log").write_bytes((self.root/"control.log").read_bytes())
            c=(self.root/"candidate.log").read_text()
            # Inject equal monotonic one-shortage increments per window, preserving final reconciliation.
            import re
            seq=0;out=[]
            for l in c.splitlines():
                if l.startswith("[nds040-window]"):
                    l=re.sub(r"underruns0=\d+",f"underruns0={3+seq}",l)
                    seq+=1;l=re.sub(r"underruns1=\d+",f"underruns1={3+seq}",l)
                if l.startswith("[nds040-end]"):l=re.sub(r"(?<!tail_)underruns=\d+",f"underruns={4+seq}",l)
                out.append(l)
            (root/"candidate.log").write_text("\n".join(out)+"\n")
            self.assertEqual(compare(self.plan,root)["decision"],"HOLD")
if __name__=="__main__":
    unittest.main(argv=[sys.argv[0]],verbosity=2)
