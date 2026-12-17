import unittest

from qa.water_low_hp import ANCHOR, check_victim, instrument


class LowHealthFall(unittest.TestCase):
    def test_setup_only_once_and_only_in_disposable_source(self):
        for nl in (b"\n", b"\r\n"):
            base = b"before" + nl + ANCHOR + nl
            result = instrument(base)
            self.assertEqual(result.count(b"QA_LOW_WATER_HP"), 1)
            self.assertNotIn(b"\n", result.replace(nl,b""))
            self.assertIn(b"Water_10",result)
            for bad in (b"",base+base,result):
                with self.assertRaises(ValueError):
                    instrument(bad)

    def setUp(self):
        self.frames = {}
        self.events = [(525,"HIT"),(526,"CAMERA"),(786,"CLEAR")]
        for t in range(419,1451):
            dead = 786<=t<1386
            wet = 524<=t<1386
            clip = next((v for a,b,v in ((526,560,140),(561,616,142),(617,682,141),(682,785,143))
                         if a<=t<b), 2 if t==525 else 0)
            self.frames[t] = {
                "KEYS":[0]*9+[clip<<16,0,0],
                "hp":[1,2 if t<526 else 0 if t<1386 else 30,12,12],
                "dead":2 if dead else 0,
                "xyz":[None,(-138,-236,-78.5) if wet else (-138,-236,-78),(-138,-236,-78)]
            }

    def audit(self):
        return check_victim(self.frames,2,self.events,[(785,2)],end=1450)

    def test_zero_health_before_delayed_native_notification(self):
        self.assertEqual(self.audit()["returned"],1386)

    def test_reject_early_reset_timeout_and_broken_animation(self):
        for t,field,value in ((700,"dead",2),(530,"KEYS",[0]*12),(600,"hp",[1,2,12,12]),
                              (1350,"dead",0),(1400,"xyz",[None,(0,0,0),(-138,-236,-78)])):
            with self.subTest(t=t):
                old=self.frames[t][field]
                self.frames[t][field]=value
                with self.assertRaises(RuntimeError):
                    self.audit()
                self.frames[t][field]=old
        self.events[2]=(766,"TIMEOUT")
        with self.assertRaises(RuntimeError):
            self.audit()
