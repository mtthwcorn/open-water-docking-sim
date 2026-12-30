import math
import unittest
from server import Bridge, Motion, G

class MotionTests(unittest.TestCase):
    def test_stationary_and_static_tilt(self):
        motion=Motion()
        for i in range(100):out=motion.update([0,0,G],[0,0,0],i*20)
        self.assertAlmostEqual(out['pitch'],0)
        self.assertAlmostEqual(out['roll'],0)
        self.assertAlmostEqual(out['movement'],0)
        tilted=Motion().update([0,G/math.sqrt(2),G/math.sqrt(2)],[0,0,0],0)
        self.assertAlmostEqual(tilted['roll'],45)

    def test_constant_rotation_sign(self):
        motion=Motion()
        for i in range(101):
            r=math.radians(i*.6)
            out=motion.update([0,G*math.sin(r),G*math.cos(r)],[30,0,0],i*20)
        self.assertAlmostEqual(out['roll'],60,delta=.2)

    def test_timestamp_restart_reinitializes(self):
        motion=Motion();motion.update([0,0,G],[0,0,0],10000)
        out=motion.update([G,0,0],[0,0,0],10)
        self.assertAlmostEqual(out['pitch'],-90)

class BridgeTests(unittest.TestCase):
    def setUp(self):self.b=Bridge('unused');self.b.connected=True
    def sample(self):
        return {'type':'sample','ms':100,'sensors':[
            {'channel':0,'address':106,'ok':True,'a':[0,0,G],'g':[0,0,0]},
            {'channel':1,'address':106,'ok':True,'a':[G,0,0],'g':[0,0,0]}]}
    def test_independent_ports_and_missing_sensor(self):
        data=self.sample();self.b.ingest(data)
        first,second=self.b.snapshot()['sensors']
        self.assertEqual(first['pitch'],0);self.assertEqual(second['pitch'],-90)
        data['ms']+=20;data['sensors'].pop();self.b.ingest(data)
        self.assertFalse(self.b.snapshot()['sensors'][1]['live'])
        data=self.sample();data['ms']=140;self.b.ingest(data)
        self.assertTrue(self.b.snapshot()['sensors'][1]['live'])
    def test_stale_disconnect_and_invalid(self):
        self.b.ingest(self.sample())
        for s in self.b.sensors.values():s['_seen']-=2
        self.assertFalse(any(s['live'] for s in self.b.snapshot()['sensors']))
        self.b.ingest(self.sample());self.b.connected=False
        self.assertFalse(any(s['live'] for s in self.b.snapshot()['sensors']))
        bad=self.sample();bad['sensors'][0]['a'][0]=float('nan')
        self.b.ingest(bad)
        self.assertTrue(math.isfinite(self.b.snapshot()['sensors'][0]['a'][0]))
        self.assertFalse(self.b.snapshot()['sensors'][0]['ok'])
        for malformed in (None, [], 1, 'bad', {'type':'sample','ms':'bad','sensors':[]}):
            self.b.ingest(malformed)

if __name__=='__main__':unittest.main()
