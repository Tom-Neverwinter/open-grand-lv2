"""Plays notes into a Zynthian's MIDI router and checks what Open Grand sends back. Run it on the Zynthian:
    /zynthian/venv/bin/python3 tools/zynthian_live_test.py
Open Grand must be the first chain, on MIDI channel 1. It is unplugged from the mixer meanwhile, so it is silent."""
import array, math, time
import jack
c=jack.Client('ogtest'); mo=c.midi_outports.register('out'); mi=c.midi_inports.register('mon'); il=c.inports.register('l'); ir=c.inports.register('r')
q=[]; got=[]; peak=[0.]; sq=[0.,0]; xr=[0]; load=[]; rec=array.array('f'); on=[False]
@c.set_process_callback
def p(n):
    mo.clear_buffer()
    while q: mo.write_midi_event(0,q.pop(0))
    for o,d in mi.incoming_midi_events(): got.append(bytes(d))
    if on[0]: rec.frombytes(bytes(il.get_buffer()))
@c.set_xrun_callback
def x(d): xr[0]+=1
P='Open_Grand-01'
for n in range(1,6):
    try: print('usb port',n,c.get_port_by_name(f'system:midi_capture_{n}').aliases)
    except Exception as e: pass
with c:
    c.connect(mo,'ZynMidiRouter:dev5_in'); c.connect('ZynMidiRouter:ch0_out',mi)
    outs=[(P+':out_l','zynmixer:input_01a',il),(P+':out_r','zynmixer:input_01b',ir)]
    for o,m,i in outs:
        c.connect(o,i)
        try: c.disconnect(o,m)
        except jack.JackError: pass
    try:
        time.sleep(.3); on[0]=True; q.append((0x90,69,90)); time.sleep(1.2); q.append((0x80,69,0)); on[0]=False
        a=list(rec); r=c.samplerate; pk=max(map(abs,a)) if a else 0; seg=a[-r//2-4800:-4800]
        def g(f): return math.hypot(sum(v*math.cos(2*math.pi*f*i/r) for i,v in enumerate(seg)),sum(v*math.sin(2*math.pi*f*i/r) for i,v in enumerate(seg)))
        best=max((440*2**(ct/1200) for ct in range(-50,51,2)),key=g); print(f'A4 at rate {r}, block {c.blocksize}: peak {pk:.3f}, pitch {best:.1f} Hz')
        got.clear()
        for cc in (1,16,17,64,112,7): q.append((0xb0,cc,0)); time.sleep(.03)
        time.sleep(.2); print('controls reaching the plugin:',sorted(b[1] for b in got if b[0]&0xf0==0xb0))
        xr[0]=0; t=time.time(); k=0; q.append((0xb0,64,127))
        while time.time()-t<20:
            q.append((0x90,28+(k*5)%61,20+(k*37)%100)); k+=1; load.append(c.cpu_load()); time.sleep(.083)
        q.append((0xb0,64,0)); q.append((0xb0,123,0)); time.sleep(.5)
        print(f'20 s of 12 notes/s, pedal down, Full quality: {xr[0]} dropouts, audio load avg {sum(load)/len(load):.0f}%, max {max(load):.0f}%')
    finally:
        for o,m,i in outs:
            try: c.connect(o,m)
            except jack.JackError: pass
print('done')
