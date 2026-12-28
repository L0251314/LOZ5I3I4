"""Validate the older binary parameter index and the on-screen name keyboard."""
from concurrent.futures import ThreadPoolExecutor
from rc2_flows import test,start,expect,submit,persist,ROOT,scenarios,scene
from pathlib import Path

def type_key(name):
    abc='1234567890qwertyuiopasdfghjkl_zxcvbnm'
    coords=[(55+76*(abc.index(c)%10),168+61*(abc.index(c)//10)) for c in name]
    return 'tap 570 354\n'+''.join(f'tap {x} {y}\n' for x,y in coords)+'tap 657 426\nsettle\n'

def legacy(api):
    tag=f'rc2_legacy{api}'
    n={45:115,46:118,47:120,48:122}[api]
    steps=start(api,677,170)+'''save opening
tap 350 145
save keys
'''+type_key('p_roll')+'''save byname
tap 371 195
save editing
tap 468 298
'''+submit('pid')+persist('pid')+'''tap 445 88
settle
save common
tap 688 91
settle
save groups
'''
    expectList=[('opening',2,['查询参数名',str(n)]),('keys',21,['查询参数']),('byname',2,['p_roll','45']),
                ('editing',18,['手动修改','p_roll'])]+expect('pid',['45','46'])+[
                ('common',2,['p_roll','46','p_pitch']),('groups',2,['PID 与前馈','动力与控制'])]
    entries=['p_roll','gyro_lpf1_type','dterm_lpf1_type','rates_type','anti_gravity_gain',
             'fpv_mix_degrees','gps_provider','bat_capacity','osd_rssi_alarm','angle_level_strength' if api==45 else 'angle_p_gain']
    for i,first in enumerate(entries):
        if i==6:steps+='tap 756 445\n'
        steps+=f'tap 303 {146+49*(i%6)}\nsettle\nsave group{i}\nkey EXIT 110\n'
        expectList.append((f'group{i}',2,['返回参数库',first,'修改'],['读取中'],0))
    test(tag,steps,expectList)
    d=ROOT/'build'/scenarios[tag]
    for f in d.glob('group*.ui'):
        ui,labels,hits=scene(f)
        assert ui['err']==0 and ui['msp']==api and ui['sent']==ui['got'],(f,ui)
        assert not [x for x in labels if x.endswith('...')],(f,labels)

if __name__=='__main__':
    with ThreadPoolExecutor(2) as pool:
        list(pool.map(legacy,[45,48,46,47]))
    print('PASS four binary parameter indexes, by-name query, PID edit, save, 40 categories')
