"""End-to-end RC2 touch scenarios. Uses only synthetic devices and a private virtual SD."""
from concurrent.futures import ThreadPoolExecutor
from flows import test,scenarios
from walk import ROOT,scene

def start(api,x,y):
    return f'''fixture {api}
wait 2300
key TELE 115
settle
tap 764 29
tap {x} {y}
settle
'''
def submit(tag):
    return f'''tap 646 432
save {tag}_confirm
tap 118 333
wait 1050
tap 550 428
settle
save {tag}_result
'''
def persist(tag):
    return f'''tap 544 401
save {tag}_save
tap 118 333
wait 1050
tap 548 428
settle
save {tag}_done
tap 152 404
settle
save {tag}_list
'''
def expect(tag,labels=(),final=True):
    v=[(tag+'_confirm',19,labels),(tag+'_result',24,['回读一致'],[],1)]
    if final:v.extend([(tag+'_save',20,['确认保存']),(tag+'_done',24,['回读一致'],[],0),(tag+'_list',2,[],[],0)])
    return v
def modes():
    tag='rc2_modes'
    steps=start(46,293,235)+'''save initial
tap 410 194
save protected
key EXIT 115
tap 395 145
save new
tap 353 130
tap 701 118
wait 1280
save listen
aux 6 1500
wait 1560
save learned
tap 675 303
tap 307 360
save preview
'''+submit('add')+persist('add')+'''tap 753 449
save second
tap 380 146
save existing
tap 102 432
save delete
'''+submit('del')+persist('del')
    test(tag,steps,[('initial',2,['新增模式范围','ARM']),('protected',22,['只读']),('new',25,['ANGLE','拨动识别']),
         ('listen',25,['停止识别']),('learned',25,['AUX 6','1300','1700','拨动识别']),('preview',25,['1325','HORIZON'])]+
         expect('add',['HORIZON','AUX 6','1325','AND'])+
         [('second',2,['06','HORIZON','AUX 6']),('existing',25,['移除此条件']),('delete',25,['核对移除'])]+expect('del',['移除']))
def ports():
    tag='rc2_uart'
    test(tag,start(48,100,235)+'''save ports
tap 413 246
save rx
key EXIT 115
tap 415 192
save port
tap 153 217
tap 307 341
save move
'''+submit('uart')+persist('uart'),[('ports',2,['串口功能','UART1']),('rx',22,['只读','保护']),
        ('port',25,['串口快捷分配']),('move',25,['核对两个串口','UART3'])]+expect('uart',['UART1','UART3','GPS']))
def adjust():
    test('rc2_adj',start(45,293,300)+'''save list
tap 395 144
save add
tap 731 110
tap 118 275
save selected
'''+submit('adj')+persist('adj'),[('list',2,['调整']),('add',25,['启用调整的开关','调节数值的通道']),
        ('selected',25,['起点','900'])]+expect('adj',['AUX']))
def reconnect():
    tag='rc2_link'
    test(tag,start(47,293,235)+'''wait 450
save before
outage 1
wait 1750
save lost
outage 0
wait 2150
settle
save connected
wait 1650
save quiet
tap 395 145
tap 352 132
'''+submit('temp')+'''tap 185 407
wait 480
outage 1
wait 1750
save lostpending
outage 0
wait 2350
settle
save blocked
''',[('before',2,['MSP 1.47']),('lost',2,[],['HORIZON','MSP 1.47']),('connected',2,['MSP 1.47','ANGLE']),
       ('quiet',2,['MSP 1.47','ANGLE'])]+expect('temp',['HORIZON'],False)+[('lostpending',2,['需核对']),('blocked',2,['需核对'],['MSP 1.47'])])
    d=ROOT/'build'/scenarios[tag]
    def sent(f):return scene(d/(f+'.ui'))[0]['sent']
    assert sent('before')<sent('connected')==sent('quiet')
    assert sent('temp_result')==sent('blocked')
def named():
    test('rc2_named',start(49,100,235)+'''save port49
tap 418 193
settle
save gpsPort
tap 140 215
save conflict
tap 145 205
tap 155 267
save rx
key EXIT 110
tap 764 29
tap 677 170
settle
tap 685 86
settle
save catalog
tap 388 293
save gyrogroup
key EXIT 110
tap 450 90
settle
save common
tap 329 190
settle
save lookup
tap 565 190
settle
save setting
tap 645 215
save setting2
'''+submit('enum')+persist('enum'),[
         ('port49',2,['GPS']),('gpsPort',26,['UART3','gps_uart']),('conflict',26,['NONE']),
         ('rx',26,['接收机']),('catalog',2,['陀螺仪']),('gyrogroup',2,['gyro_lpf1_type']),
         ('common',2,['常用参数']),('lookup',2,['lookup']),('setting',26,['PT1']),
         ('setting2',26,['PT2','仅写入此参数'])]+expect('enum',['gyro_lpf1_type','PT2']))
def keypad():
    steps=start(46,293,105)+'''tap 342 187
tap 674 356
save pad
tap 723 248
tap 723 248
tap 723 248
save outside
tap 626 423
save denied
tap 270 424
tap 452 185
tap 726 185
save inside
tap 624 423
save draft
'''+submit('integer')+persist('integer')
    test('rc2_number',steps,[('pad',18,['输入数值']),('outside',18,['999','请检查允许范围']),
         ('denied',18,['999','输入数值']),('inside',18,['46']),('draft',18,['手动修改','46'])]+
         expect('integer',['45','46']))
    d=ROOT/'build'/scenarios['rc2_number']
    assert scene(d/'draft.ui')[0]['sent']==scene(d/'pad.ui')[0]['sent']
def negative():
    from index_flows import type_key
    test('rc2_signed',start(49,677,170)+'''tap 350 145
'''+type_key('rssi_offset')+'''save result
tap 355 193
settle
save value
tap 684 240
save signed
tap 462 340
tap 468 118
tap 592 344
save negative
tap 621 435
save minus
'''+submit('signed')+persist('signed'),[('result',2,['rssi_offset','-5']),('value',26,['-5']),
        ('signed',26,['输入数值']),('negative',26,['-10']),('minus',26,['-10'])]+expect('signed',['rssi_offset','-10']))
def filters():
    steps=start(46,293,105)+'''tap 641 88
settle
tap 750 447
tap 751 447
save filters
tap 406 243
save pair
tap 183 172
tap 721 111
tap 571 338
tap 571 338
tap 587 420
save missing
tap 571 167
tap 586 108
tap 580 338
tap 580 338
tap 609 418
save paired
'''+submit('pair')+persist('pair')
    test('rc2_filters',steps,[('filters',2,['陷波']),('pair',18,['同时修改两项']),
        ('missing',18,['300 Hz','两个有效']),('paired',18,['300 Hz','200 Hz','同时临时写入'])]+
        expect('pair',['300','200','中心频率']))
def fallback():
    tag='rc2_fallback'
    steps=start(49,677,170)+'''tap 673 92
settle
tap 373 146
tap 411 193
settle
save fallback
tap 623 425
save classic
tap 471 295
'''+submit('alias')+persist('alias')+'''key EXIT 110
tap 385 294
tap 757 449
tap 414 143
settle
save linked
tap 625 425
save pair
'''
    test(tag,steps,[('fallback',26,['vbat_sag_compensation','进入编辑','配置块']),
        ('classic',18,['手动修改','vbat_sag_compensation'])]+expect('alias',['vbat_sag_compensation'])+
        [('linked',26,['关联字段']),('pair',18,['陷波','同时修改两项'])])
def port49():
    test('rc2_uart49',start(49,100,235)+'''tap 406 195
settle
tap 605 209
save conflict
tap 384 204
save vcp
tap 152 264
save rx
tap 143 208
save none
'''+submit('port49')+persist('port49'),[('conflict',26,['已被占用']),('vcp',26,['端口受保护']),
         ('rx',26,['接收机正在使用']),('none',26,['NONE','重启核对'])]+expect('port49',['gps_uart','NONE']))
def only49():
    with ThreadPoolExecutor(2) as pool:
        jobs=[pool.submit(f) for f in [fallback,port49]]
        for j in jobs:j.result()
def profiles():
    steps=start(49,100,430)+'''tap 484 88
settle
save profiles
tap 329 143
save picker
tap 281 190
save selected
'''+submit('profile')+persist('profile')+'''tap 763 30
tap 294 105
settle
save newpid
tap 719 351
settle
tap 333 145
tap 121 191
'''+submit('old')+persist('old')+'''tap 763 30
tap 294 105
settle
save oldpid
'''
    test('rc2_profiles',steps,[('profiles',2,['配置组','Rates','电池配置组']),
       ('picker',18,['目标组','核对切换']),('selected',18,['核对切换'])]+
       expect('profile',['切换至第 2 组'])+[('newpid',2,['PID  2','46'])]+
       expect('old',['切换至第 1 组'])+[('oldpid',2,['PID  1','45'])])
if __name__=='__main__':
    with ThreadPoolExecutor(2) as pool:
        jobs=[pool.submit(f) for f in [modes,ports,adjust,reconnect,named,keypad,negative,filters,fallback,port49,profiles]]
        errors=[]
        for job in jobs:
            try:job.result()
            except Exception as e:errors.append(str(e));print('ERROR',e,flush=True)
        if errors:raise SystemExit(1)
    print('PASS RC2 route, adjustment, reconnect, named setting and checkpoint workflows')
