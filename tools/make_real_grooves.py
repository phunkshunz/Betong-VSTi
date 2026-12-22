#!/usr/bin/env python3
"""Original BETONG one-shots. No imported recordings or external samples.
96 kHz synthesis, lowpass/resample to 48 kHz PCM24; deterministic noise;
role-specific peak calibration, decay and edge taper. Standard Python only.
"""
import math, random, struct, wave, pathlib, sys
from array import array
S=96000; PI=math.pi; TAU=2*PI
ROOT=pathlib.Path(sys.argv[1]); ROOT.mkdir(parents=True,exist_ok=True)
PALETTE=[
("K",["Core_Dry","Deep_Pressure","Tight_Impact","Round_Warm","Sub_Dub","Steel_Thump","Short_Rubber","Weighted_Pulse"],.78),
("H",["Closed_Dry","Closed_Silk","Closed_Metal","Closed_Tight","Open_Dark","Open_Air","Open_Steel","Open_Soft","Tick_Dry","Tick_Paper","Tick_Metal","Tick_Late","Shaker_Dark","Shaker_Dry","Shaker_Air","Shaker_Tight"],.24),
("C",["Clap_Dry","Clap_Soft","Clap_Wide","Clap_Industrial","Snare_Dry","Snare_Tight","Snare_Dark","Snare_Room","Rim_Dry","Rim_Metal","Rim_Wood","Rim_Short"],.42),
("P",["Skin_Low","Skin_Mid","Skin_High","Rubber_Tom","Pipe_Low","Pipe_Mid","Pipe_High","Steel_Short","Wood_Tick","Wood_Clack","Metal_Tick","Metal_Ring","Valve_Dry","Valve_Late","Valve_Dark","Valve_Soft","Cloth_Shake","Sand_Shake","Brush_Dry","Chain_Short","Pebble","Spring","Hollow_Tap","Rubber_Tap"],.37),
("B",["Sub_Soft","Sub_Roll","Muted_Pulse","Low_Rubber","Short_Warm","Low_Dub","Bodied_Tap","Dry_Push"],.40),
("S",["Dub_Minor","Dub_Fifth","Dub_Sus","Dub_Third","Chord_Dry","Chord_Dark","Chord_Warm","Chord_Tight"],.31),
("L",["Tuned_Tap","Hollow_Ring","Filtered_Pulse","Tuned_Metal","Soft_Pluck","Dark_Pluck","Dry_Interval","Muted_Interval"],.29),
("T",["Dust_Dark","Air_Dry","Room_Soft","Motor_Texture","Filtered_Rush","Tunnel_Soft","Sand_Dark","Air_Warm"],.20),
("V",["Breath_Low","Breath_High","Formant_Dark","Formant_Soft"],.20),
("X",["Short_Sweep","Soft_Impact","Dub_Exhale","Dark_Brush"],.23),
("F",["Muted_Anvil","Soft_Iron","Hollow_Pipe","Deep_Skin"],.34),
("Lp",["Pocket_130bpm","Shuffled_130bpm","Syncopated_130bpm","Metal_130bpm"],.31)]
def write(name, a, peak):
    # Blackman windowed sinc at .225 cycles/sample of source (21.6k).
    w=[(2*.225 if k==0 else math.sin(TAU*.225*k)/(PI*k))*(.42+.5*math.cos(PI*k/16)+.08*math.cos(TAU*k/16)) for k in range(-16,17)]
    z=sum(w);w=[v/z for v in w];padded=[0.0]*16+a+[0.0]*16
    y=[sum(padded[i+j]*coef for j,coef in enumerate(w)) for i in range(0,len(a),2)]
    # DC removal without subtracting a fixed offset; soft onset and final 8ms.
    dc=0.;c=1-math.exp(-TAU*8/48000)
    for i,v in enumerate(y):
        dc+=c*(v-dc);y[i]=(v-dc)*min(1,i/16,(len(y)-1-i)/384)
    mx=max(abs(v) for v in y);g=peak/max(mx,1e-8);buf=bytearray()
    for v in y:buf.extend(int(max(-8388607,min(8388607,round(v*g*8388607)))).to_bytes(3,'little',signed=True))
    with wave.open(str(ROOT/(name+'.wav')),'wb') as f:f.setnchannels(1);f.setsampwidth(3);f.setframerate(48000);f.writeframes(buf)
def synth(cat,j,n):
    rng=random.Random(310855+sum(map(ord,cat))*137+j*179)
    duration={'K':.55,'H':.36 if 4<=j<8 else .22 if j>=12 else .12,'C':.31,'P':.35,'B':.36,'S':.7,'L':.40,'T':.55,'V':.4,'X':.7,'F':.4,'Lp':4*60/130}[cat]
    a=[];lp=hp=lp2=0.;phase=0.;freq=[49,46,54,51,43,56,59,48][j%8];tau=[.12,.17,.078,.115,.21,.089,.065,.14][j%8]
    c=1-math.exp(-TAU*(2500+350*(j%6))/S);c2=1-math.exp(-TAU*(5500+600*(j%4))/S)
    def env(t,tau):return math.exp(-t/tau)
    for i in range(round(S*duration)):
        t=i/S;noise=rng.uniform(-1,1);lp+=c*(noise-lp);hp=noise-lp;lp2+=c2*(hp-lp2)
        if cat=='K':
            phase+=TAU*(freq+(90+15*(j%4))*env(t,.009+.003*(j%3)))/S
            v=math.sin(phase)*env(t,tau)+.115*math.sin(phase*2)*env(t,.047)+.08*lp2*env(t,.006)
        elif cat=='H':
            decay=(.09+.018*(j%4)) if 4<=j<8 else (.047+.007*(j%4)) if j>=12 else (.016+.006*(j%4))
            metal=sum(math.sin(TAU*f*(1+.024*(j%7))*t+q*.57) for q,f in enumerate((2903,4199,6321,8539,11681,13931)))/6
            v=(.62*lp2+.38*metal)*env(t,decay)
            if j>=12:v*=.54+.46*math.sin(TAU*19*t)**2
        elif cat=='C':
            if j<4:
                burst=sum(env(t-o,.010) for o in (0,.011,.022) if t>=o)
                v=(.65*lp2+.42*lp)*(burst+.29*env(t,.06+.008*j))
            elif j<8:
                v=.45*math.sin(TAU*(145+19*j)*t)*env(t,.040)+.84*lp2*env(t,.058+.007*(j%4))
            else:v=.75*math.sin(TAU*(460+42*j)*t)*env(t,.014)+.22*lp2*env(t,.022)
        elif cat in ('P','F'):
            base=91+29*(j%8)
            modal=(math.sin(TAU*base*t)+.47*math.sin(TAU*base*(1.71+.035*j)*t)+.19*math.sin(TAU*base*2.39*t))*env(t,.032+.007*(j%5))
            v=modal*.78+(.24+.025*(j%4))*lp2*env(t,.009+.004*(j%4))
            if 8<=j<12:v=.45*modal+.7*math.sin(TAU*(980+119*j)*t)*env(t,.012)+.23*lp2*env(t,.013)
            if 16<=j<20:v=.75*lp2*env(t,.041+.009*(j%4))*(.65+.35*math.sin(TAU*23*t)**2)
        elif cat=='B':
            f=43.65 if j%2==0 else 49
            v=(math.sin(TAU*f*t)+.12*math.sin(TAU*2*f*t)*env(t,.06))*env(t,.065+.014*j)
        elif cat in ('S','L'):
            f=87.3*(1+j%2*.122);intervals=[1,1.189207,1.498307] if j%4==0 else [1,1.498307,2] if j%4==1 else [1,1.33484,1.498307] if j%4==2 else [1,1.259921,1.498307]
            if cat=='L':intervals=intervals[:2]
            v=sum((math.sin(TAU*f*r*t)+.16*math.sin(TAU*f*r*2*t))*env(t,.065+.018*(j%4)) for r in intervals)/len(intervals)
        elif cat=='Lp':
            beat=60/130;step=beat/4;idx=int(t/step);q=t%step
            v=(lp2*.7+.25*math.sin(TAU*(190+36*j)*q))*env(q,.032) if idx%[3,5,7,4][j] in (1,2) else 0
        else:
            v=(.55*lp+.35*lp2+.12*math.sin(TAU*(213+49*j)*t))*env(t,.07+.025*j)
            if cat=='V':v*=.35+.65*env(t-.045,.11) if t>=.045 else .35
            if cat=='X':v*=math.sin(PI*t/duration)
        a.append(v)
    write(n,a,dict((c,p) for c,_,p in PALETTE)[cat])
for cat, names, peak in PALETTE:
    for j,n in enumerate(names):synth(cat,j,f"{cat}RG{j+1:02d}_{n}")
print(sum(len(x[1]) for x in PALETTE),'original PCM24 one-shots')
