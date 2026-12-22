import copy
import json
import os
from pathlib import Path
import random
import sqlite3
import subprocess
import sys
import tempfile
import unittest
import uuid

from ledger import Ledger, balances, encode
from rules import R, THRESHOLDS, SITES, LIMIT, Refused, award, checked, fee, level
import world


class Guild(unittest.TestCase):
    def setUp(self):
        self.l = Ledger(':memory:',set(range(1,13)))
        for n in 'abc':
            self.l.enroll(n,0)
        self.now = 1

    def p(self,n='a'):
        return self.l.w['players'][n]

    def request(self,op,k=0,n='a',price=2):
        return dict(op=op,arg=k,price=price,key=uuid.uuid4().hex,seq=self.p(n)['seq']+1)

    def do(self,op,k=0,n='a',price=2):
        return self.l.apply(n,self.request(op,k,n,price),self.now,set('abc'))

    def reject(self,*args):
        before = encode(self.l.w)
        with self.assertRaises(Refused):
            self.do(*args)
        self.assertEqual(before,encode(self.l.w))

    def tick(self,count=1,online='abc'):
        for _ in range(count):
            self.l.advance(50,self.now,set(online))

    def fixture(self,n='a',gold=0,stock=(),xp=0,site=-1):
        w=copy.deepcopy(self.l.w)
        p=w['players'][n]
        world.reward(w,p,gold,xp)
        for k in stock:
            world.grant(w,p,k)
        p['site']=site
        self.l.commit(w,'test','fixture',self.now,[])

    def tearDown(self):
        self.l.audit()
        self.l.db.close()

    def test_class_roster(self):
        self.assertEqual(self.p()['look'],3)
        for expected in (4,5,0,1,2,3):
            self.do('look')
            self.assertEqual(self.p()['look'],expected)

    def test_curve(self):
        self.assertEqual([90,140,210,300,410],[v['need'] for v in R['levels'][1:6]])
        for i,x in enumerate(THRESHOLDS,1):
            self.assertEqual(level(x),i)
            if x:
                self.assertEqual(level(x-1),i-1)
        self.assertEqual(level(LIMIT),100)
        self.fixture(xp=1731)
        self.assertEqual((level(self.p()['xp']),self.p()['hp']),(7,152))
        for bad in [True, -1, 3.5, LIMIT+1]:
            self.assertRaises(Refused,checked,bad)
        self.fixture(gold=LIMIT)
        self.assertRaises(Refused,self.fixture,gold=1)
        self.assertEqual(R['maps'][-1],[58,65,66])
        for a,b in zip(R['maps'],R['maps'][1:]):
            self.assertEqual(a[1]-b[0],4)
        self.assertEqual([sum(R['ranks'][s[0]]['xp'] for s in c['sites']) for c in R['routes']],
                         [124,124,267,322,894])
        self.assertEqual(sum(R['species'][s[0]]['coin'] for s in SITES[:66]),186)
        self.assertEqual((R['species'][10]['rank'],R['species'][10]['coin']),(3,2))
        self.assertEqual(R['ranks'][7]['xp']*5,215)
        self.assertEqual(R['ranks'][3]['xp']*5,90)
        self.assertEqual(sum(R['goods'][k][1] for k in [3,4,5,7,0,1])+R['Forge'],R['Standalone'])

    def test_early_recovery_and_no_starter_profit(self):
        self.assertRaises(Refused,self.l.enroll,'a',0)
        for k in (0,2,8):
            self.reject('list',k)
            self.reject('sell',k)
        self.reject('buy',3)
        self.do('lesson')
        self.reject('lesson')
        self.do('waylight')
        self.do('lesson')
        self.assertEqual(self.p()['mana'],1)
        self.do('look')
        self.assertEqual(len(self.p()['bag']),3)
        self.reject('craft')
        self.reject('forge')
        self.reject('buy',-1)

    def test_wearables_and_supplies(self):
        self.fixture(gold=25)
        for k in (3,4,5):
            self.do('buy',k)
            self.do('use',k)
            self.reject('sell',k)
            self.reject('buy',k)
        self.assertEqual(world.mana_limit(self.p()),2)
        self.do('forge')
        self.assertEqual(world.mana_limit(self.p()),3)
        self.reject('buy',5)
        self.reject('sell',6)
        self.do('lesson')
        self.do('buy',1)
        self.do('use',1)
        self.reject('use',6)
        for _ in range(5):
            self.do('buy',0)
        self.reject('buy',0)
        self.reject('use',4)
        self.p().update(hp=1,res=0)
        self.do('use',0)
        self.do('use',2)
        self.assertEqual((self.p()['hp'],self.p()['res']),(41,60000))
        self.do('buy',7)
        self.do('use',7)
        self.assertEqual((self.p()['hp'],self.p()['res']),(56,85000))
        self.tick(10)
        self.assertEqual(self.p()['res'],88500)
        self.do('sprint',0)
        self.assertEqual(self.p()['res']%R['Drain'],88500%R['Drain'])
        self.assertLess(self.p()['eta'],15000)
        self.reject('act')

    def test_vendor_and_recipes(self):
        self.fixture(gold=100,stock=[9,9,19])
        for k in [3,4,5,7]*3:
            initial=self.p()['coin']
            self.do('buy',k)
            self.do('sell',k)
            self.assertLessEqual(self.p()['coin'],initial)
        self.do('craft')
        self.assertEqual(len(world.items(self.p(),0)),2)
        self.reject('craft')
        self.do('errand')
        self.reject('errand')
        self.assertEqual(self.p()['xp'],R['Errand'])

    def test_disconnected_support_and_late_join(self):
        self.fixture(site=0)
        self.fixture('b',site=0)
        self.do('party')
        self.do('party',n='b')
        self.do('act')
        self.do('act',n='b')
        self.tick(9)
        self.fixture('c',site=0)
        self.reject('act',0,'c')
        self.tick(30,'ac')
        self.assertEqual([self.p(n)['xp'] for n in 'abc'],[9,0,0])
        self.reject('act')
        self.reject('buy',1)
        self.l.advance(51000,1,set('abc'))
        self.reject('act')
        self.l.advance(3000,1,set())
        self.assertEqual(self.l.w['dens'][0]['gen'],2)
        self.l.enabled.remove(1)
        self.reject('act')

    def test_pack_death_and_cooldown(self):
        self.fixture(site=73)
        self.do('star')
        self.reject('star')
        self.tick(16)
        self.assertEqual(self.l.w['dens'][73]['hp'][0],94-32)
        self.tick(290)
        self.assertEqual(self.p()['site'],-2)
        self.assertEqual(self.p()['hp'],80)
        self.assertEqual(self.p()['coin'],0)
        self.assertEqual(award(1,99,1),1)
        self.assertLess(award(9,1,2),award(9,9,2))

    def test_fair_rotation_and_idle(self):
        for n in 'abc':
            self.fixture(n,site=0)
            self.do('party',n=n)
        for j in range(6):
            self.do('act',n='a')
            self.do('act',n='b')
            self.tick(30)
            self.l.advance(55000,1,set())
        self.assertEqual([self.p(n)['coin'] for n in 'abc'],[3,3,0])
        self.assertEqual([len(self.p(n)['bag']) for n in 'abc'],[6,6,3])
        self.assertEqual(self.p('c')['xp'],0)

    def test_listing_and_compensation(self):
        self.fixture(stock=[9,9,9])
        self.fixture('b',gold=100)
        self.do('list',9,price=100)
        self.do('list',9,price=100)
        one,two=world.offers(self.l.w,'b')
        self.reject('take',two,'b')
        self.reject('cancel',one,'b')
        self.reject('take',one)
        self.do('take',one,'b')
        self.reject('take',one,'b')
        self.assertEqual((self.p()['coin'],self.l.w['treasury'],self.l.w['burn']),(96,1,3))
        self.l.reverse(one,3)
        self.assertRaises(Refused,self.l.reverse,one,4)
        self.assertEqual(self.p('b')['coin'],100)
        self.now+=86400
        self.tick()
        self.assertFalse(self.l.w['orders'])
        self.assertEqual(len(self.p()['bag']),6)

    def test_split_fees(self):
        rng=random.Random(813)
        for bps in (0,1,400,5000):
            carry=route=gross=net=keep=burn=0
            for _ in range(2000):
                price=rng.randint(2,100)
                a,b,c,carry,route=fee(price,carry,route,bps)
                self.assertGreater(a,0)
                net+=a
                keep+=b
                burn+=c
                gross+=price
            self.assertEqual((net,keep,burn,carry,route),fee(gross,0,0,bps))

    def test_replay_and_business_identity(self):
        self.fixture(gold=5)
        c=self.request('buy',3)
        for _ in range(3):
            self.l.apply('a',c,0,{'a'})
        self.assertEqual(self.p()['coin'],2)
        for bad in [dict(c,arg=4),dict(c,seq=3,key='abcdefgh'),dict(c,coin=50),dict(c,key='')]:
            self.assertRaises(Refused,self.l.apply,'a',bad,0,{'a'})
        self.assertRaises(sqlite3.IntegrityError,self.l.commit,self.l.w,'test','again',1,[dict(id='starter/a')])

    def test_belt_recipe_and_rollback(self):
        self.fixture(stock=[4,18,20,18,19,9,20],gold=10)
        self.do('use',4)
        self.do('craft',18)
        self.assertEqual([len(world.items(self.p(),k)) for k in range(3)],[3,2,3])
        self.do('craft',18)
        self.reject('craft',9)
        self.assertEqual(self.p()['coin'],8)
        self.assertTrue(world.items(self.p(),9))
        self.assertTrue(world.items(self.p(),20))

    def test_group_boundaries(self):
        fight={'guard':dict(team='red',hit=0,guard=50,heal=0),
               'tank':dict(team='blue',hit=12,guard=4,heal=0),
               'healer':dict(team='blue',hit=0,guard=0,heal=6),
               'idle':dict(team='blue',hit=0,guard=0,heal=0),
               'last':dict(team='green',hit=1,guard=0,heal=0)}
        self.assertEqual(world.winners(fight),['healer','tank'])
        for size in [1,2,3,5,10,32]:
            self.assertLessEqual(award(7,7,size)*size,2*R['ranks'][7]['xp'])
        c=self.request('party')
        self.l.apply('a',dict(c,team=2),0,{'a'})
        self.do('party',n='b')
        self.assertNotEqual(self.p()['party'],self.p('b')['party'])
        self.reject('act',0,'c')

    def test_failed_import_and_unknown_operation(self):
        c=self.request('look')
        for extra in [dict(player='b'),dict(xp=10000),dict(save={}),dict(coin=50)]:
            self.assertRaises(Refused,self.l.apply,'a',dict(c,**extra),0,{'a'})
        self.reject('deposit',3)
        self.reject('withdraw',3)
        self.reject('use',-4)
        self.reject('buy',True)

    def test_crash_during_write(self):
        with tempfile.TemporaryDirectory() as directory:
            db=Path(directory)/'interrupt'
            l=Ledger(db,{1})
            l.enroll('x',1)
            w=copy.deepcopy(l.w)
            world.reward(w,w['players']['x'],10)
            world.grant(w,w['players']['x'],9)
            l.commit(w,'test','fixture',1,[])
            l.enroll('y',2)
            l.apply('x',dict(op='list',arg=9,key='listing1',seq=1),3,set())
            o=int(next(iter(l.w['orders'])))
            w=copy.deepcopy(l.w)
            world.reward(w,w['players']['y'],3)
            l.commit(w,'test','fixture',3,[])
            before=l.audit()
            l.db.close()
            code="""from ledger import Ledger
import os,sys
l=Ledger(sys.argv[1],{1},lambda reason:os._exit(47))
l.apply('y',dict(op='take',arg=int(sys.argv[2]),key='purchase1',seq=1),4,set())
"""
            r=subprocess.run([sys.executable,'-B','-c',code,str(db),str(o)],cwd=Path(__file__).parent)
            self.assertEqual(r.returncode,47)
            l=Ledger(db,{1})
            self.assertEqual(l.audit(),before)
            l.apply('y',dict(op='take',arg=o,key='purchase1',seq=1),4,set())
            self.assertEqual(l.audit()['escrow'],0)
            l.db.close()


if __name__=='__main__':
    unittest.main(verbosity=2)
