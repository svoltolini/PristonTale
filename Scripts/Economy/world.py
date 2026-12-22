"""Windbell local vertical slice. Pure operations on a transaction's private state."""
import math
import random

from rules import (BAG, BELL, DROPS, LEVELS, PACKS, R, SITES, THRESHOLDS,
                   TOWN, award, brew, checked, fee, level, require)


def stats(p):
    return LEVELS[level(p['xp'])]


def items(p, k):
    return [uid for uid, kind in p['bag'].items() if kind == k]


def limit(p):
    return R['Belt'] if 4 in p['worn'] else R['Pouch']


def mana_limit(p):
    return R['manaCaps'][2 if 6 in p['worn'] else int(5 in p['worn'])]


def spawn(i, generation):
    k = SITES[i][0]
    rank = R['species'][k]['rank'] if k <= 10 else 0
    count = random.Random(i*1000003+generation).randint(3, 5) if i in PACKS else 1
    hp = R['ranks'][rank]['hp'] if rank else 1
    return dict(gen=generation, hp=[hp]*count, rest=0, fight={}, eligible=[],
                next=[0]*count, rank=rank, kind=k)


def fresh():
    return dict(version=R['Version'], clock=0, issue=0, burn=0, treasury=0,
                serial=0, rotation={}, players={}, orders={},
                dens=[spawn(i, 1) for i in range(len(SITES))])


def next_id(w):
    w['serial'] = checked(w['serial']+1, 2147483647)
    return str(w['serial'])


def grant(w, p, k, bound=False):
    require(k >= 3 or len(items(p, k)) < limit(p), 'Potion belt full')
    require(k not in range(3, 7) or not items(p, k), 'Already owned')
    require(k != 5 or not items(p, 6), 'Already forged')
    uid = ('bound-' if bound else '') + next_id(w)
    p['bag'][uid] = k
    return uid


def create(w, name):
    require(name not in w['players'], 'Already enrolled')
    p = dict(seq=0, xp=0, coin=0, hunt=0, hp=LEVELS[1]['hp'], mana=0,
             res=R['Reserve']*1000, rest=0, star=0, learned=False, quest=False,
             look=3, party=0, site=TOWN, eta=0, bag={}, worn=[], carry=0, route=0,
             note='Welcome to Sunwell')
    w['players'][name] = p
    for k in (0, 2, 8):
        grant(w, p, k, True)


def spend(w, p, cost):
    require(p['coin'] >= checked(cost), 'Need more coins')
    p['coin'] -= cost
    w['burn'] = checked(w['burn']+cost)


def reward(w, p, gold, xp=0):
    w['issue'] = checked(w['issue']+checked(gold))
    p['coin'] = checked(p['coin']+gold)
    old = level(p['xp'])
    p['xp'] = min(THRESHOLDS[-1], checked(p['xp']+checked(xp)))
    if old != level(p['xp']):
        p['hp'] = stats(p)['hp']


def remove(p, k):
    require(items(p, k), 'Missing '+BAG[k])
    uid = sorted(items(p, k), key=lambda s: not s.startswith('bound-'))[0]
    del p['bag'][uid]
    return uid


def use(p, k):
    require(items(p, k), 'Not in bag')
    if 3 <= k <= 6:
        if k in p['worn']:
            require(k != 4 or all(len(items(p,j)) <= R['Pouch'] for j in range(3)), 'Empty belt first')
            require(k < 5 or p['mana'] <= 1, 'Spend extra mana first')
            p['worn'].remove(k)
        else:
            p['worn'].append(k)
        return
    old = p['hp'], p['mana'], p['res']
    if k in (0,7):
        p['hp'] = min(stats(p)['hp'], p['hp']+R['Heal' if k == 0 else 'BreadHP'])
    if k == 1 and p['learned']:
        p['mana'] = min(mana_limit(p), p['mana']+R['Mana'])
    if k in (2,7):
        p['res'] = min(R['Reserve']*1000, p['res']+1000*R['Tonic' if k == 2 else 'BreadRES'])
    require(old != (p['hp'],p['mana'],p['res']), 'Cannot use now')
    remove(p, k)


def offers(w, name):
    return sorted((int(o) for o,d in w['orders'].items() if d['seller'] != name),
                  key=lambda o: (w['orders'][str(o)]['price'], o))


def trade(w, name, op, arg, price, wall, events):
    p = w['players'][name]
    if op == 'list':
        checked(arg, len(BAG)-1)
        require(arg >= 9, 'Only earned materials')
        net = fee(price,p['carry'],p['route'])[0]
        uid = remove(p, arg)
        require(not uid.startswith('bound-'), 'Restricted')
        n = next_id(w)
        w['orders'][n] = dict(seller=name, uid=uid, kind=arg, price=price, expires=wall+86400)
        return f'Listed {BAG[arg]} for {price} · expected net {net}'
    o = str(arg)
    d = w['orders'].get(o)
    require(d and wall < d['expires'], 'Offer closed')
    seller = d['seller']
    s = w['players'][seller]
    if op == 'cancel':
        require(name == seller, 'Only your own listing')
        s['bag'][d['uid']] = d['kind']
    else:
        require(seller != name, 'Own offer')
        require(not any(w['orders'][str(x)]['kind'] == d['kind']
                        for x in offers(w,name)[:offers(w,name).index(arg)]), 'Earlier offer available')
        gross = d['price']
        net, keep, retire, s['carry'], s['route'] = fee(gross, s['carry'], s['route'])
        require(p['coin'] >= gross, 'Need more coins')
        p['coin'] -= gross
        s['coin'] = checked(s['coin']+net)
        w['treasury'] = checked(w['treasury']+keep)
        w['burn'] = checked(w['burn']+retire)
        p['bag'][d['uid']] = d['kind']
        s['note'] = f"Sold {BAG[d['kind']]} · received {net}"
        events.append(dict(id='fill/'+o, buyer=name, net=net, treasury=keep, retired=retire, **d))
    del w['orders'][o]
    return 'Offer cancelled' if op == 'cancel' else 'Bought '+BAG[d['kind']]


def position(site):
    return (51000,20000) if site < 0 else tuple(SITES[site][1:])


def travel(p, to, fast):
    require(TOWN <= to < len(SITES) and to != p['site'], 'Choose another stop')
    # The town coach connects to East Bell. In the vale use straight-line
    # survey distances, rounded up. Travel is locked until actual arrival.
    distance = math.ceil(math.dist(position(p['site']), position(to)))
    speed = R['Run']*(R['Boots'] if 3 in p['worn'] else 100)//100
    full = (1000*distance+speed-1)//speed
    rush = min(p['res']//R['Drain'], (full*100+R['Sprint']-1)//R['Sprint']) if fast else 0
    p['res'] -= rush*R['Drain']
    p['eta'] = max(1, full-rush*(R['Sprint']-100)//100)+(2000 if TOWN in (p['site'],to) else 0)
    p['site'] = to


def group(name,p):
    return '#'+str(p['party']) if p['party'] else name


def command(w, name, cmd, wall, online, enabled, events):
    p = w['players'][name]
    op, arg, price = cmd['op'], cmd.get('arg',0), cmd.get('price',2)
    require(type(arg) is int and type(price) is int, 'Integers required')
    require(not p['eta'], 'Still travelling')
    site = p['site']
    den = w['dens'][site] if site >= 0 else None
    if op == 'use':
        use(p, checked(arg,len(BAG)-1))
        return BAG[arg]
    if op == 'go' or op == 'sprint':
        travel(p, arg, op == 'sprint')
        if den:
            den['fight'].pop(name,None)
            if not den['fight'] and den['rank']:
                den['hp'] = [R['ranks'][den['rank']]['hp'] if h else 0 for h in den['hp']]
            if name in den['eligible']:
                den['eligible'].remove(name)
        return 'On the road'
    if op in ('party','look'):
        require(not den or not den['fight'], 'Finish this hunt first')
        if op == 'party':
            new = 0 if p['party'] else checked(cmd.get('team',1),999)
            require(p['party'] or new, 'Choose a party')
            require(not new or sum(q['party']==new for q in w['players'].values())<32, 'Party full')
            p['party'] = new
        else:
            p['look'] = (p['look']+1)%6
        return 'Party updated' if op == 'party' else 'Outfit changed'
    if op in ('act','star','aid','guard'):
        require(den and den['kind'] in enabled and any(den['hp']), 'No live target')
        k, now = den['kind'], w['clock']
        if k >= 11:
            require(op == 'act', 'Gather by hand')
            grant(w,p,k+8)
            den['hp'][0] = 0
            den['rest'] = now+1000*R['HerbRest']
            events.append(dict(id=f"gather/{site}/{den['gen']}", owner=name))
            return '+1 '+DROPS[k]
        pack = site in PACKS
        caster = R['species'][k]['caster']
        fight = den['fight']
        if not fight:
            den['eligible'] = sorted(n for n,q in w['players'].items()
                                     if n in online and q['site']==site and not q['eta'])
            den['next'] = [now+(R['FirstPack']+i*R['Stagger'] if pack else
                                R['FirstSpell' if caster else 'First']) for i in range(len(den['hp']))]
        require(name in den['eligible'], 'Arrived after the pull')
        f = fight.setdefault(name,dict(hit=0,guard=0,heal=0,next=0,star=False,team=group(name,p)))
        if op == 'aid':
            allies = [n for n,a in fight.items() if n!=name and a['team']==f['team'] and n in online]
            require(allies, 'No nearby party member')
            q = min((w['players'][n] for n in allies),key=lambda a:a['hp']-stats(a)['hp'])
            heal = min(R['Heal'],stats(q)['hp']-q['hp'])
            require(heal>0, 'No injury')
            remove(p,0)
            q['hp'] += heal
            f['heal'] += heal
            return f'Healed {heal} HP'
        if op == 'guard':
            require(not f['next'], 'Already attacking')
            return 'Guarding'
        if op == 'star':
            require(pack and now>=p['star'] and not f['star'], 'Starfall unavailable')
            p['star'] = now+R['Cooldown']
            # Resolve near-simultaneous releases in a common impact tick.
            # Delay the earlier one, never shorten a wind-up or extend the
            # cohort beyond 150 ms from its first cast.
            start = min((a['began'] for a in fight.values() if a['star'] and
                         now-a['began']<=150),default=now)
            for a in fight.values():
                if a['star'] and a['began']==start:
                    a['next'] = now+R['Star']
            f.update(star=True,began=start,next=now+R['Star'])
        else:
            require(not f['next'], 'Already attacking')
            f['next'] = now+R['Cast']
        return 'Starfall cast' if op=='star' else 'Hunt started'
    require(site==TOWN, 'Return to the Sunwell stalls')
    if op in ('list','take','cancel'):
        return trade(w,name,op,arg,price,wall,events)
    if op in ('buy','sell'):
        cost = R['goods'][checked(arg,8)][1]
        require(cost, 'Unavailable')
        if op=='buy':
            spend(w,p,cost)
            grant(w,p,arg)
        else:
            require(arg>=3 and arg not in p['worn'], 'Cannot sell')
            require(not remove(p,arg).startswith('bound-'), 'Restricted')
            reward(w,p,R['Resale'])
        return ('Bought ' if op=='buy' else 'Sold ')+BAG[arg]
    if op=='forge':
        remove(p,5)
        remove(p,8)
        spend(w,p,R['Forge'])
        grant(w,p,6,True)
        if 5 in p['worn']:
            p['worn'].remove(5)
            p['worn'].append(6)
        return 'Sunwell clasp forged'
    if op=='craft':
        # One animal material and one plant. Validate the whole batch.
        beast = next((k for k in range(9,19) if items(p,k)),None)
        require(beast is not None, 'Bring a monster drop')
        remove(p, arg if 9<=arg<=18 else beast)
        remove(p,19 if items(p,19) else 20)
        spend(w,p,R['Recipe'])
        doses = brew(4 in p['worn'])
        for kind in doses:
            grant(w,p,kind,True)
        return 'Brewed two of each potion' if 4 in p['worn'] else 'Brewed life and vigour'
    if op=='lesson':
        require(not p['learned'] or not (p['mana'] or p['coin'] or items(p,1)), 'No emergency')
        p.update(learned=True,mana=1)
        return 'Waylight ready'
    if op=='waylight':
        require(p['mana'] and p['learned'], 'Need mana')
        p['mana'] -= 1
        p['note'] = 'Waylight · West cart → East Bell → Pear Rows'
        return 'Follow the west lane to the cart'
    if op=='errand':
        require(not p['quest'], 'Already delivered')
        remove(p,9)
        p['quest'] = True
        reward(w,p,0,R['Errand'])
        events.append(dict(id='errand/'+name))
        return 'Clover delivered'
    require(False,'Unknown request')


def winners(fight):
    # Rank teams by effective contribution, tie by first engagement.
    scores = {}
    for f in fight.values():
        points = f['hit']+f['guard']+f['heal']
        if points:
            scores[f['team']] = scores.get(f['team'],0)+points
    attacking = {a['team'] for a in fight.values() if a['hit']}
    best = max((team for team in scores if team in attacking), key=scores.get)
    return sorted(n for n,f in fight.items() if f['team']==best and
                  f['hit']+f['guard']+f['heal']>0)


def settle(w, site, den, slot, events):
    team = winners(den['fight'])
    key = ','.join(team)
    turn = w['rotation'].get(key,0)
    w['rotation'][key] = checked(turn+1)
    count, k = len(team), den['kind']
    pool = R['species'][k]['coin']
    event = dict(id=f"kill/{site}/{den['gen']}/{slot}", awards={}, kind=k,
                 credit={n:[f['hit'],f['guard'],f['heal']] for n,f in den['fight'].items()})
    for i,n in enumerate(team):
        p = w['players'][n]
        gold = pool//count+int((i-turn)%count < pool%count)
        xp = award(den['rank'],level(p['xp']),count)
        before = p['xp']
        reward(w,p,gold,xp)
        p['hunt'] = checked(p['hunt']+gold)
        uid = grant(w,p,k+8) if i==(turn+1)%count else None
        event['awards'][n] = [p['xp']-before,gold,uid]
        p['note'] = f"+{p['xp']-before} XP"+(f' · +{gold} c' if gold else '')+(' · '+DROPS[k] if uid else '')
    events.append(event)


def tick(w, dt, wall, online, events):
    w['clock'] = now = checked(w['clock']+dt)
    for o,d in list(w['orders'].items()):
        if wall>=d['expires']:
            w['players'][d['seller']]['bag'][d['uid']] = d['kind']
            del w['orders'][o]
            events.append(dict(id='expiry/'+o))
    for name,p in w['players'].items():
        if name not in online:
            continue
        if p['eta']:
            p['eta'] = max(0,p['eta']-dt)
        else:
            p['res'] = min(R['Reserve']*1000,p['res']+dt*R['Restore'])
        site = p['site']
        if p['hp']<stats(p)['hp'] and now>=p['rest'] and (site<0 or name not in w['dens'][site]['fight']):
            p['hp'] = min(stats(p)['hp'],p['hp']+R['Road' if site<0 else 'Field'])
            p['rest'] = now+R['RestTick']
    for site,d in enumerate(w['dens']):
        pack = site in PACKS
        f = d['fight']
        if not f and d['rest'] and now>=d['rest']:
            dist = R['PackClear' if pack else 'KeepClear']
            if not any(n in online and not p['eta'] and p['site']>=0 and
                       math.dist(position(site),position(p['site']))<dist for n,p in w['players'].items()):
                w['dens'][site] = spawn(site,checked(d['gen']+1))
            else:
                d['rest'] = now+2000
        if not f:
            continue
        for n in list(f):
            if n not in online:
                del f[n]
                d['eligible'].remove(n)
        hp = d['hp']
        rank = R['ranks'][d['rank']]
        caster = R['species'][d['kind']]['caster']
        # Impacts within the same tick share effective damage. No overkill credit.
        pending = []
        for n,a in f.items():
            if a['next'] and now>=a['next']:
                damage = stats(w['players'][n])['star' if a['star'] else 'hit']
                pending.append((n,damage,a['star']))
                a.update(next=now+R['Basic'],star=False)
        first = next(i for i,h in enumerate(hp) if h)
        killed = []
        for i,h in enumerate(hp):
            hits = [(n,v) for n,v,star in pending if star or first==i]
            total = sum(v for n,v in hits)
            if h and hits:
                for n,v in hits:
                    f[n]['hit'] += max(1,min(h,total)*v//total)
                hp[i] = max(0,h-total)
                if not hp[i]:
                    killed.append(i)
                    d['rest'] = now+1000*(R['PackRest'] if pack else rank['rest'])
        for slot in killed:
            settle(w,site,d,slot,events)
        for i,h in enumerate(hp):
            if f and h and now>=d['next'][i]:
                n = next(iter(f))
                p = w['players'][n]
                hurt = rank['pack' if pack else 'hit']
                p['hp'] -= hurt
                p['rest'] = now+R['RestDelay']
                f[n]['guard'] += hurt
                d['next'][i] = now+(random.randint(R['BiteMin'],R['BiteMax']) if pack
                                   else R['RepeatSpell' if caster else 'Repeat'])
                if p['hp']<=0:
                    p.update(site=BELL,hp=stats(p)['hp'],note='Recovered at East Bell')
                    del f[n]
                    d['eligible'].remove(n)
        if not any(hp):
            f.clear()
        if not f or not any(a['next'] for a in f.values()) and all(a['heal'] for a in f.values()):
            f.clear()
            d['hp'] = [rank['hp'] if h else 0 for h in hp]
