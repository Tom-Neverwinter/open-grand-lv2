# Checks the Zynthian screen without a Zynthian: python test/widget.py src/zynthian_widget_open_grand.py
import sys,types,tkinter as tk,importlib.util
from types import SimpleNamespace as N
sent=[]
zc=types.ModuleType('zyncoder'); zy=types.ModuleType('zyncoder.zyncore'); zy.lib_zyncore=N(ui_send_ccontrol_change=lambda *a: sent.append(a)); sys.modules.update({'zyncoder':zc,'zyncoder.zyncore':zy})
root=tk.Tk(); root.withdraw()
z=types.ModuleType('zyngui'); cfg=types.ModuleType('zyngui.zynthian_gui_config'); b=types.ModuleType('zyngui.zynthian_widget_base')
cfg.font_family='Arial'; cfg.color_panel_bg='#3a424d'; cfg.color_panel_tx='#ffffff'
class Base(tk.Frame):
    returns=True
    def __init__(s,p): super().__init__(p); s.width=s.height=1; s.zyngui_control=ctrl; s.processor=None; s.monitors={}
    def on_size(s,e):
        if (e.width,e.height)==(s.width,s.height): return False if s.returns else None
        s.width,s.height=e.width,e.height; return True if s.returns else None
    def set_processor(s,p): s.processor=p
b.zynthian_widget_base=Base; z.zynthian_gui_config=cfg; z.zynthian_widget_base=b
sys.modules.update({'zyngui':z,'zyngui.zynthian_gui_config':cfg,'zyngui.zynthian_widget_base':b})
pages={'Sound':[],'Playing':[],'Setup':[]}; proc=N(get_ctrl_screens=lambda:pages,current_screen_index=0,midi_chan=0,controllers_dict={'instrument':N(value=0)}); ctrl=N(sidebar_shown=True)
sp=importlib.util.spec_from_file_location('w',sys.argv[1]); m=importlib.util.module_from_spec(sp); sp.loader.exec_module(m)
def lit(w): return [n for n,(bx,l,t) in zip(m.PAGES,w.tabs) if w.widget_canvas.itemcget(l,'fill')==m.ACCENT]
for old in (True,False):
    Base.returns=not old; ctrl=N(sidebar_shown=True); w=m.zynthian_widget_open_grand(root); w.set_processor(proc); w.on_size(N(width=594,height=440)); assert w.ready
    for i,n in enumerate(pages):
        proc.current_screen_index=i+(1 if old else 0)
        if old: ctrl.screen_title=n; ctrl.screen_processor=proc
        w.refresh_gui(); assert lit(w)==[n],(old,n,lit(w))
    proc.current_screen_index=9; ctrl.screen_title='MIDI Controllers'; w.refresh_gui(); assert lit(w)==[],lit(w)

import re
from pathlib import Path
proc.controllers_dict['instrument'].value=3; w.refresh_gui(); assert w.conn and len(sent)==len(w.stops)
page=Path('web/index.html').read_text(encoding='utf-8'); org=Path('src/organ.h').read_text(encoding='utf-8')
ccs=[int(x) for x in re.findall(r'\d+',org.split('tabs[TABS] = {')[1].split('}')[0])]
assert set(ccs)==set(w.stops)-{3,9,82}; assert '83' in page; assert set(m.REGISTRATIONS['Theatre'])=={ccs[i] for i in (1,2,7,11,12,15,16,28,29,31)}
for n,v in m.REGISTRATIONS.items(): assert re.search("'"+n+"': \\["+', '.join(map(str,v))+"\\]",page),n
def tap(action_cc,val=None):
    sent.clear(); w.press(action_cc,val); return list(sent)
assert tap(90)==[(0,90,127)] and tap(90)==[(0,90,0)] and tap(3,7)==[(0,3,7)] and tap(3,7)==[(0,3,0)] and tap(9,4)==[(0,9,51)]
assert len(tap('registration','Cancel'))==45 and not any(w.stops[c] for c in m.REGISTERED)
for i,a in enumerate(w.spots):  # the middle of each spot reaches that spot
    x,y=(a[0]+a[2])/2,(a[1]+a[3])/2; hit=next(s for s in w.spots if s[0]<=x<s[2] and s[1]<=y<s[3]); assert hit is a,i
    assert 0<=a[0]<a[2]<=594 and a[3]<=440
def shown(): return {t[0] for a in m.ARCS for g in a for t in g if t[0] in w.lamps}
assert not m.CHIME in shown() and len(shown())==36
for old in (42,43):
    proc.controllers_dict['instrument'].value=old; w.refresh_gui(); assert shown()&set(m.ONLY_553)==set() and m.CHIME in shown() and len(shown())==30
w.press(3,7); proc.controllers_dict['instrument'].value=0; w.refresh_gui(); assert w.stops[3]==0; proc.controllers_dict['instrument'].value=43; w.refresh_gui()
w.show_memory(); w.on_press(N(x=5,y=5)); assert not w.widget_canvas.find_withtag('memory')
proc.controllers_dict['instrument'].value=0; w.refresh_gui(); assert not w.conn and not w.widget_canvas.find_withtag('conn')
print('piano screen ok on both versions')
