// SPDX-License-Identifier: GPL-3.0-or-later
// Host adapters only. The switch cases are read from pinned upstream BF sources.
// No disk, USB, RF, EEPROM or motor access from this executable.
#include "flight_sim.h"
#include <memory>
#include <cstring>
#ifdef NDEBUG
#error Assertions are required
#endif
#define USE_SERVOS
#define USE_DSHOT_TELEMETRY
#define USE_RC_SMOOTHING_FILTER
#define USE_RX_EXPRESSLRS
#define USE_SERIALRX
enum {
  MSP_SET_MODE_RANGE=35,MSP_SET_ADJUSTMENT_RANGE=53,MSP2_COMMON_SET_SERIAL_CONFIG=0x100a,
  MSP_SET_SERVO_CONFIGURATION=212,MSP_SET_ACC_TRIM=239,MSP_SET_GPS_CONFIG=223,
  MSP_SET_MOTOR_CONFIG=222,MSP_SET_RX_CONFIG=45,MSP_RESULT_ERROR=-1,
  MAX_MODE_ACTIVATION_CONDITION_COUNT=20,MAX_AUX_CHANNEL_COUNT=14,MAX_MODE_RANGE_STEP=48,
  MAX_ADJUSTMENT_RANGE_COUNT=30,ADJUSTMENT_FUNCTION_COUNT=64,MAX_SUPPORTED_SERVOS=8,
  MODELOGIC_AND=1,ACC_TRIM_MAX=300,PWM_SERVO_MIN=750,PWM_SERVO_MAX=2250,SERVO_RATE_MAX=100,
  PWM_PULSE_MIN=750,PWM_PULSE_MAX=2250,MOTOR_POLE_COUNT_MIN=4,
  PWM_RANGE_MIN=1000,PWM_RANGE_MAX=2000,RC_SMOOTHING_AUTO_FACTOR_MIN=0,RC_SMOOTHING_AUTO_FACTOR_MAX=250,
  RX_MIDRC_MIN=1200,RX_MIDRC_MAX=1700,RX_MIN_CHECK_MAX=1300,RX_FPV_CAM_ANGLE_MAX=90,
  SPEKTRUM_SAT_BIND_MAX=10,TABLE_SERIAL_RX=0,TABLE_GPS_PROVIDER=1,TABLE_GPS_SBAS_MODE=2
};
struct sbuf_t {const uint8_t* p;unsigned remain;};
static unsigned sbufBytesRemaining(sbuf_t* s){return s->remain;}
static uint8_t sbufReadU8(sbuf_t* s){assert(s->remain);--s->remain;return *s->p++;}
static uint16_t sbufReadU16(sbuf_t* s){unsigned l=sbufReadU8(s);return l|(sbufReadU8(s)<<8);}
static uint32_t sbufReadU32(sbuf_t* s){uint32_t l=sbufReadU16(s);return l|(uint32_t(sbufReadU16(s))<<16);}
static void sbufReadData(sbuf_t* s,uint8_t* dest,unsigned n){for(unsigned i=0;i<n;++i)dest[i]=sbufReadU8(s);}
static int constrain(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
static uint8_t sbufReadU8Constrained(sbuf_t* s,int l,int r){return constrain(sbufReadU8(s),l,r);}
static uint16_t sbufReadU16Constrained(sbuf_t* s,int l,int r){return constrain(sbufReadU16(s),l,r);}
static int16_t sbufReadS16Constrained(sbuf_t* s,int l,int r){return constrain(int16_t(sbufReadU16(s)),l,r);}
static uint8_t sbufReadLookupIndex(sbuf_t* s,int){return sbufReadU8(s);}
static void configRebootUpdateCheckU8(uint8_t* p,int val){*p=val;}
struct range_t {uint8_t startStep,endStep;};
struct modeActivationCondition_t {uint8_t modeId,auxChannelIndex,modeLogic,linkedTo;range_t range;};
struct adjustmentRange_t {
  uint8_t auxChannelIndex,adjustmentConfig,auxSwitchChannelIndex;
  range_t range;uint16_t adjustmentCenter,adjustmentScale;
};
struct serialPortConfig_t {
  uint8_t identifier;uint32_t functionMask;
  uint8_t msp_baudrateIndex,gps_baudrateIndex,telemetry_baudrateIndex,blackbox_baudrateIndex;
};
struct box_t {uint8_t boxId;};
static const box_t* findBoxByPermanentId(int id){
  static const box_t boxes[]={{0},{61},{62}};
  return id>=0&&id<=2?&boxes[id]:nullptr;
}
static modeActivationCondition_t modes[20];
static adjustmentRange_t adjustments[30];
static serialPortConfig_t ports[256];
static int modeReset,adjReset;
static void rcControlsInit(){++modeReset;}
static void activeAdjustmentRangeReset(){++adjReset;}
static modeActivationCondition_t* modeActivationConditionsMutable(unsigned n){assert(n<20);return modes+n;}
static adjustmentRange_t* adjustmentRangesMutable(unsigned n){assert(n<30);return adjustments+n;}
static serialPortConfig_t* serialFindPortConfigurationMutable(unsigned n){assert(n<256);return ports+n;}
struct servo_t {uint16_t min,max,middle;int8_t rate;uint8_t forwardFromChannel;uint32_t reversedSources;};
static servo_t servos[8];
static servo_t* servoParamsMutable(unsigned n){assert(n<8);return servos+n;}
static struct {struct {struct {int16_t pitch,roll;} values;}accelerometerTrims;} acc;
static auto* accelerometerConfigMutable(){return &acc;}
static struct {
  uint8_t provider,sbasMode,autoConfig,autoBaud,gps_set_home_point_once,gps_ublox_use_galileo;
} gps;
static auto* gpsConfigMutable(){return &gps;}
static struct {
  uint16_t minthrottle,maxthrottle,mincommand,kv;
  uint8_t motorPoleCount; struct {uint8_t useDshotTelemetry;}dev;
} motor;
static auto* motorConfigMutable(){return &motor;}
static struct {
  uint16_t maxcheck,midrc,mincheck,rx_min_usec,rx_max_usec;
  uint8_t serialrx_provider,spektrum_sat_bind,airModeActivateThreshold,fpvCamAngleDegrees,
   rc_smoothing_setpoint_cutoff,rc_smoothing_feedforward_cutoff,rc_smoothing_throttle_cutoff,
   rc_smoothing_auto_factor_throttle,rc_smoothing_auto_factor_rpy,rc_smoothing_mode,rc_smoothing;
} rx;
static auto* rxConfigMutable(){return &rx;}
static struct {uint8_t UID[6],modelId;} bindInfo;
static auto* rxExpressLrsSpiConfigMutable(){return &bindInfo;}

// Storage adapters for the optional features enabled by this test fixture.
// The test proves layout and representative in-range values. It does not
// simulate signal processing, physical endpoints or target-specific limits.
#define USE_FEEDFORWARD
#define USE_ITERM_RELAX
#define USE_ABSOLUTE_CONTROL
#define USE_THROTTLE_BOOST
#define USE_ACRO_TRAINER
#define USE_D_MIN
#define USE_D_MAX
#define USE_INTEGRATED_YAW_CONTROL
#define USE_DYN_IDLE
#define USE_BATTERY_VOLTAGE_SAG_COMPENSATION
#define USE_THRUST_LINEARIZATION
#define USE_DYN_LPF
#define USE_DYN_NOTCH_FILTER
#define USE_RPM_FILTER
static int MIN(int a,int b){return std::min(a,b);}
enum {
  MSP_SET_PID=202,MSP_SET_RC_TUNING=204,MSP_SET_PID_ADVANCED=95,MSP_SET_FILTER_CONFIG=93,
  MSP_SET_BATTERY_CONFIG=33, MSP_SET_VTX_CONFIG=89,
  PID_ROLL=0, PID_PITCH, PID_YAW,PID_LEVEL,PID_MAG,PID_ITEM_COUNT,
  FD_ROLL=0,FD_PITCH,FD_YAW, TABLE_FEEDFORWARD_AVERAGING=0,
  TABLE_ITERM_RELAX,TABLE_ITERM_RELAX_TYPE,TABLE_TPA_MODE,TABLE_RATES_TYPE,
  TABLE_VOLTAGE_METER,TABLE_CURRENT_METER,TABLE_VTX_LOW_POWER_DISARM,
  DYN_NOTCH_COUNT_MAX=5,RPM_FILTER_HARMONICS_MAX=3,RPM_FILTER_Q_MIN=250,RPM_FILTER_Q_MAX=3000,
  RPM_FILTER_FADE_RANGE_HZ_MAX=250,RPM_FILTER_WEIGHT_MAX=100,RPM_FILTER_MIN_HZ_MIN=30,RPM_FILTER_MIN_HZ_MAX=200,
  DYN_NOTCH_Q_MIN=1,DYN_NOTCH_Q_MAX=1000,DYN_NOTCH_MIN_HZ_MIN=20,DYN_NOTCH_MIN_HZ_MAX=250,
  DYN_NOTCH_MAX_HZ_MIN=200,DYN_NOTCH_MAX_HZ_MAX=1000,LPF_MAX_HZ=1000,YAW_LOWPASS_HZ_MAX=500,
  DYN_LPF_MAX_HZ=1000,DTERM_LPF1_DYN_EXPO_MAX=10,
  PID_GAIN_MAX=250,F_GAIN_MAX=1000,ANGLE_LIMIT_MIN=10,ANGLE_LIMIT_MAX=80,ANGLE_P_GAIN_MAX=200,
  HORIZON_LEVEL_STRENGTH_MAX=100,HORIZON_LIMIT_STICKS_MIN=10,HORIZON_LIMIT_STICKS_MAX=200,
  ANTI_GRAVITY_GAIN_OFF=0,ANTI_GRAVITY_GAIN_MAX=250,ITERM_RELAX_CUTOFF_MIN=1,ITERM_RELAX_CUTOFF_MAX=50,
  RATE_ACCEL_LIMIT_MAX=500,THROTTLE_BOOST_MAX=100,ACRO_TRAINER_ANGLE_LIMIT_MIN=10,ACRO_TRAINER_ANGLE_LIMIT_MAX=80,
  D_MAX_GAIN_MAX=100,D_MAX_ADVANCE_MAX=200,THRUST_LINEARIZATION_MAX=150,VBAT_SAG_COMPENSATION_MAX=150,
  DYN_IDLE_MIN_RPM_MAX=200,FEEDFORWARD_TRANSITION_MAX=100,FEEDFORWARD_SMOOTH_FACTOR_MAX=95,
  FEEDFORWARD_JITTER_FACTOR_MAX=20,FEEDFORWARD_BOOST_MAX=50,FEEDFORWARD_MAX_RATE_LIMIT_MAX=200,TPA_MAX=100,
  MOTOR_OUTPUT_LIMIT_PERCENT_MIN=1,MOTOR_OUTPUT_LIMIT_PERCENT_MAX=100,AUTO_PROFILE_CELL_COUNT_CHANGE=-1,
  MAX_AUTO_DETECT_CELL_COUNT=8,CONTROL_RATE_CONFIG_RC_RATES_MIN=1,CONTROL_RATE_CONFIG_RC_EXPO_MAX=100,
  CONTROL_RATE_CONFIG_THR_MID_MAX=100,CONTROL_RATE_CONFIG_THR_EXPO_MAX=100,CONTROL_RATE_CONFIG_THR_HOVER_MAX=100,
  CONTROL_RATE_CONFIG_THROTTLE_LIMIT_PERCENT_MIN=25,CONTROL_RATE_CONFIG_THROTTLE_LIMIT_PERCENT_MAX=100,
  CONTROL_RATE_CONFIG_RATE_LIMIT_MIN=100,CONTROL_RATE_CONFIG_RATE_LIMIT_MAX=1998,
  VBAT_CELL_VOTAGE_RANGE_MIN=100,VBAT_CELL_VOTAGE_RANGE_MAX=500,VTXDEV_UNKNOWN=255,
  VTXCOMMON_MSP_BANDCHAN_CHKVAL=63,VTX_SETTINGS_MAX_FREQUENCY_MHZ=5999,VTX_TABLE_MAX_POWER_LEVELS=8,
  VTX_STATUS_PIT_MODE=1,VTX_TABLE_MAX_BANDS=8,VTX_TABLE_MAX_CHANNELS=8
};
static int sbufReadS8Constrained(sbuf_t* s,int l,int r){return constrain(int8_t(sbufReadU8(s)),l,r);}
static const struct {unsigned valueCount;} lookupTables[]={{4}};
struct Gains {int P,I,D,F;};
struct Profile {
  Gains pid[5];
  int feedforward_transition,rateAccelLimit,yawRateAccelLimit,levelAngleLimit,angle_limit,anti_gravity_gain,
  iterm_rotation,iterm_relax,iterm_relax_type,abs_control_gain,throttle_boost,acro_trainer_angle_limit,
  d_min[3],d_min_gain,d_min_advance,use_integrated_yaw,integrated_yaw_relax,iterm_relax_cutoff,
  motor_output_limit,auto_profile_cell_count,dyn_idle_min_rpm,feedforward_averaging,feedforward_smooth_factor,
  feedforward_boost,feedforward_max_rate_limit,feedforward_jitter_factor,vbat_sag_compensation,
  thrustLinearization,tpa_mode,tpa_rate,tpa_breakpoint,d_max[3],d_max_gain,d_max_advance,
  dterm_lpf1_static_hz,yaw_lowpass_hz,dterm_notch_hz,dterm_notch_cutoff,dterm_lpf1_type,dterm_lpf2_static_hz,
  dterm_lpf2_type,dterm_lpf1_dyn_min_hz,dterm_lpf1_dyn_max_hz,dterm_lpf1_dyn_expo;
};
static Profile profile,*currentPidProfile=&profile;
struct Rates {
  int rcRates[3],rcExpo[3],rates[3],thrMid8,thrExpo8,throttle_limit_type,throttle_limit_percent,
      rate_limit[3],rates_type,thrHover8;
};
static Rates rates,*currentControlRateProfile=&rates;
static struct {
  int gyro_lpf1_static_hz,gyro_soft_notch_hz_1,gyro_soft_notch_cutoff_1,gyro_soft_notch_hz_2,gyro_soft_notch_cutoff_2,
   gyro_hardware_lpf,gyro_lpf2_static_hz,gyro_lpf1_type,gyro_lpf2_type,gyro_lpf1_dyn_min_hz,gyro_lpf1_dyn_max_hz;
} gyro;
static struct {int dyn_notch_q,dyn_notch_min_hz,dyn_notch_max_hz,dyn_notch_count;} notch;
static struct {int rpm_filter_harmonics,rpm_filter_min_hz,rpm_filter_fade_range_hz,rpm_filter_q,rpm_filter_weights[3];} rpm;
static auto* gyroConfigMutable(){return &gyro;}
static auto* dynNotchConfigMutable(){return &notch;}
static auto* rpmFilterConfigMutable(){return &rpm;}
static void validateAndFixGyroConfig(){}
static void gyroInitFilters(){}
static void initRcProcessing(){}
static void initEscEndpoints(){}
static void mixerInitProfile(){}
static void pidInitFilters(Profile*){}
static void pidInitConfig(Profile*){}
struct batteryProfile_t {int vbatmincellvoltage,vbatmaxcellvoltage,vbatwarningcellvoltage,batteryCapacity;};
static struct batteryStore: batteryProfile_t {int voltageMeterSource,currentMeterSource;} battery;
static batteryStore* batteryConfigMutable(){return &battery;}
static batteryProfile_t* batteryProfilesMutable(int index){assert(index==0);return &battery;}
static struct {int activeBatteryProfile;} systemImage;
static auto* systemConfig(){return &systemImage;}
struct vtxDevice_t {int band,channel,freq,power,lowPowerDisarm,pitModeFreq;};
static vtxDevice_t video;
using vtxDevType_e=int;
static vtxDevice_t* vtxCommonDevice(){return &video;}
static vtxDevice_t* vtxSettingsConfigMutable(){return &video;}
static int vtxCommonGetDeviceType(vtxDevice_t*){return 3;}
static int vtxCommonLookupFrequency(vtxDevice_t*,int band,int ch){assert(band==5&&ch==1);return 5658;}
static void vtxCommonGetStatus(vtxDevice_t*,unsigned* v){*v=0;}
static void vtxCommonSetPitMode(vtxDevice_t*,int){assert(!"unexpected pit command");}
enum {MSP_SELECT_SETTING=210, RATEPROFILE_MASK=128, BATTERYPROFILE_MASK=64,
      BATTERY_PROFILE_COUNT=3, PID_PROFILE_COUNT=4, CONTROL_RATE_PROFILE_COUNT=4, ARMED=1};
static int chosenPid,chosenRate,chosenBattery;
static void changePidProfile(int index){chosenPid=index;}
static void changeControlRateProfile(int index){chosenRate=index;}
static void changeBatteryProfile(int index){chosenBattery=index;}
static bool ARMING_FLAG(int){return false;}
// The 1.49 CLI handler is kept intact. Bind it to a small synthetic setting
// store to exercise name, '=' trimming, enum echoes and metadata pagination.
enum {MSP2_CLI_SETTING=0x3010,MSP2_CLI_SETTING_INFO=0x3011,MSP_PORT_INBUF_SIZE=192,CLI_IN_BUFFER_SIZE=256};
#define _Static_assert static_assert
static uint8_t* sbufPtr(sbuf_t* s){return const_cast<uint8_t*>(s->p);}
static void sbufReadData(sbuf_t* s,char* dest,unsigned n){sbufReadData(s,reinterpret_cast<uint8_t*>(dest),n);}
static void sbufAdvance(sbuf_t* s,unsigned n){assert(n<=s->remain);s->p+=n;s->remain-=n;}
static void sbufWriteU16(sbuf_t* s,unsigned v){assert(s->remain>=2);loz::put16(sbufPtr(s),v);sbufAdvance(s,2);}
static std::string activeSetting="PT1";
static bool cliSetSettingByName(const char* command){
  if(strcmp(command,"gyro_lpf1_type = PT3"))return false;
  activeSetting="PT3";return true;
}
static int cliGetSettingByName(const char* name,char* out,int cap){
  if(strcmp(name,"gyro_lpf1_type"))return -1;
  int n=snprintf(out,cap,"%s = %s",name,activeSetting.c_str());return n>=cap?-1:n;
}
static int cliGetSettingInfoByName(const char* name,int offset,char* out,int cap,int* total){
  if(strcmp(name,"gyro_lpf1_type"))return -1;
  const char* meta="pgn=4\ntype=lookup\nvalues=PT1,BIQUAD,PT2,PT3\ndefault=PT1\n";
  *total=int(strlen(meta));int n=std::min(*total-offset,cap);
  if(n>0)memcpy(out,meta+offset,n);
  return n;
}
#include "bf_handlers.inc"
static void namedHandlerTest(){
  using namespace loz;
  auto b=std::make_unique<Block[]>(256);
  const char* name="gyro_lpf1_type";const auto n=unsigned(strlen(name));
  auto dispatch=[&](int cmd,const uint8_t* bytes,unsigned len,Block& result,unsigned cap){
    sbuf_t dest{result.p,cap},src{bytes,len};
    assert(!acceptNamed(cmd,&src,&dest)&&!src.remain);
    result.n=cap-dest.remain;result.state=Block::OK;
  };
  auto read=[&](){dispatch(0x3010,(const uint8_t*)name,n,b[CustomGet],128);};read();
  uint8_t request[43]{};memcpy(request,name,n);
  for(int i=0,off=0;i<4;++i){
    put16(request+n+1,off);auto& page=b[metaPart(i)];
    dispatch(0x3011,request,n+3,page,23);off+=page.n-2;
    if(off>=page.w(0))break;
  }
  SettingSpec spec;Change change;Block result;
  assert(change.makeNamed(name,3,49,b.get(),spec)&&spec.pages==3);
  dispatch(change.code,change.data,change.len,result,128);
  assert(result.same(change.desired)&&activeSetting=="PT3");
  read();assert(b[CustomGet].same(change.desired));
  printf("MSP 1.49 named: request, 3 metadata pages, SET echo and independent GET verified\n");
}


int main(){
  namedHandlerTest();
  using namespace loz;
  int (*run[])(unsigned,sbuf_t*)={accept45,accept46,accept47,accept48,accept49};
  for(int api=45;api<=49;++api){
    test::FC fc(api);auto data=std::make_unique<Block[]>(256);
    Block* b=data.get();
    for(int k=0;k<256;k++)if(!fc.state[k].empty()){
      auto& x=fc.state[k];assert(x.size()<=Block::limit);
      b[k].state=Block::OK;b[k].n=x.size();memcpy(b[k].p,x.data(),x.size());
    }
    Change c;int seen=0;
    auto send=[&](){
      assert(c.code&&c.len&&c.len<=sizeof(c.data));
      if(std::getenv("LOZ_TRACE_HANDLERS"))fprintf(stderr,"testing 1.%d cmd %u len %d off %d\n",api,c.code,c.len,c.field.off);
      sbuf_t buf{c.data,c.len};
      assert(!run[api-45](c.code,&buf)&&!buf.remain);
      b[c.field.key].copy(c.desired);
      if(c.code==35)b[238].copy(c.modeExtra);
      ++seen;
    };
    auto apply=[&](int k,int o,int val){assert(c.make(Param(k,o),val,api,b));send();};
    ModeRoute m;assert(m.load(b,5,2));m.aux=3;m.low=16;m.high=32;m.logic=1;
    modeReset=0;assert(c.makeMode(m,api,b));send();
    auto& actual=modes[5];assert(actual.modeId==62&&actual.auxChannelIndex==3);
    assert(actual.range.startStep==16&&actual.range.endStep==32&&actual.modeLogic==1&&!actual.linkedTo);
    m.remove=true;assert(c.makeMode(m,api,b));send();
    assert(!actual.modeId&&!actual.auxChannelIndex&&!actual.modeLogic&&!actual.range.endStep&&modeReset==2);
    AdjRoute a;assert(a.load(b,api,1));a.control=5;a.source=4;a.type=13;
    adjReset=0;assert(c.makeAdjustment(a,api,b));send();
    auto& adj=adjustments[1];assert(adj.auxChannelIndex==5&&adj.auxSwitchChannelIndex==4);
    assert(adj.adjustmentConfig==13&&adj.range.startStep==32&&adj.range.endStep==48);
    a.remove=true;assert(c.makeAdjustment(a,api,b));send();
    assert(!adj.adjustmentConfig&&!adj.range.endStep&&adjReset==2);
    if(api<49){
      auto& r=b[PortsV2];int first=r.b(10),rxport=r.b(19),old=r.b(28),vtx=r.b(37);
      ports[old].functionMask=2;ports[rxport].functionMask=64;
      PortRoute p;assert(p.load(api,r,1));p.choice=3;p.speed[1]=4;
      assert(c.makePort(p,api,b));send();
      assert(ports[first].functionMask==2&&ports[first].gps_baudrateIndex==4);
      assert(ports[first].msp_baudrateIndex==5&&!ports[old].functionMask);
      assert(p.load(api,r,4));p.choice=2;assert(c.makePort(p,api,b));send();
      assert(ports[vtx].functionMask==131073&&ports[rxport].functionMask==64);
    }
    chosenPid=chosenRate=chosenBattery=-1;
    loz::test::Data none;
    auto statusPacket=fc.read(150,none);
    b[150].n=statusPacket.size();memcpy(b[150].p,statusPacket.data(),b[150].n);
    Status active;assert(active.parse(api,b[150],b[119]));
    for(int k=0;k<(api>=48?3:2);k++){
      assert(c.makeProfile(k,2,api,b,active));
      sbuf_t buf{c.data,c.len};assert(!run[api-45](c.code,&buf)&&!buf.remain);++seen;
      assert((k==0?chosenPid:k==1?chosenRate:chosenBattery)==2);
    }
    profile={};rates={};gyro={};rpm={};video={};battery={};
    apply(112,0,57);apply(112,9,58);apply(112,10,80);apply(112,11,70);
    assert(profile.pid[0].P==57&&profile.pid[1].I==84&&profile.pid[3].P==58&&profile.pid[3].I==80&&profile.pid[3].D==70);
    apply(94,21,95);apply(94,32,145);apply(94,39,api<47?31:42);
    apply(94,51,22);apply(94,59,1375);apply(94,49,120);
    assert(profile.pid[0].F==145&&profile.pid[1].F==125&&profile.pid[2].F==120);
    assert((api<47?profile.d_min[0]==31:profile.d_max[0]==42)&&
      profile.feedforward_smooth_factor==22&&profile.tpa_breakpoint==1375&&
      profile.anti_gravity_gain==95&&profile.dyn_idle_min_rpm==120);
    apply(111,0,9);apply(111,12,12);apply(111,10,19);apply(111,18,1700);
    assert(rates.rcRates[0]==9&&rates.rcRates[1]==12&&rates.rcRates[2]==7&&rates.rcExpo[2]==19);
    assert(rates.rates_type==3&&rates.rate_limit[1]==1700&&rates.throttle_limit_percent==100);
    apply(92,20,310);apply(92,1,90);apply(92,3,210);apply(92,39,345);apply(92,47,6);
    if(api>=48){apply(92,51,640);apply(92,54,95);assert(rpm.rpm_filter_q==640&&rpm.rpm_filter_weights[1]==95);}
    assert(gyro.gyro_lpf1_static_hz==310&&profile.dterm_lpf1_static_hz==90&&profile.yaw_lowpass_hz==210&&
           profile.dterm_lpf1_dyn_expo==6&&notch.dyn_notch_q==345&&rpm.rpm_filter_harmonics==3);
    FilterPair pair;assert(pair.load(api,b[92],5));pair.hz[0]=300;pair.hz[1]=200;
    assert(c.makePair(pair,api,b));send();assert(gyro.gyro_soft_notch_hz_1==300&&gyro.gyro_soft_notch_cutoff_1==200);
    assert(pair.load(api,b[92],9));pair.hz[0]=350;pair.hz[1]=240;
    assert(c.makePair(pair,api,b));send();assert(profile.dterm_notch_hz==350&&profile.dterm_notch_cutoff==240);
    apply(32,3,1860);apply(32,11,355);
    assert(battery.batteryCapacity==1860&&battery.vbatwarningcellvoltage==355&&battery.vbatmaxcellvoltage==430);
    apply(88,3,2);apply(88,8,2);
    assert(video.band==5&&video.channel==1&&video.freq==5658&&video.power==2&&video.lowPowerDisarm==2);
    apply(120,6,-65);assert(servos[0].rate==-65&&servos[0].min==1000&&servos[0].max==2000);
    assert(servos[0].middle==1500&&servos[0].forwardFromChannel==255);
    apply(240,0,-43);apply(240,2,75);
    assert(acc.accelerometerTrims.values.pitch==-43&&acc.accelerometerTrims.values.roll==75);
    apply(132,4,1);assert(gps.provider==1&&gps.autoConfig&&gps.autoBaud&&gps.gps_set_home_point_once&&gps.gps_ublox_use_galileo);
    apply(131,7,12);assert(motor.motorPoleCount==12&&motor.dev.useDshotTelemetry==1&&motor.maxthrottle==2000&&motor.mincommand==1000);
    if(api==49){apply(131,10,1975);assert(motor.kv==1975&&motor.motorPoleCount==12);}
    memset(&bindInfo,0x33,sizeof(bindInfo));rx={};
    apply(44,22,32);apply(44,25,90);apply(44,26,85);
    if(api>=47)apply(44,27,33);
    apply(44,30,41);apply(44,31,0);
    assert(rx.serialrx_provider==9&&rx.mincheck==1050&&rx.maxcheck==1900&&rx.midrc==1500);
    assert(rx.rx_min_usec==885&&rx.rx_max_usec==2115&&rx.airModeActivateThreshold==35);
    assert(rx.fpvCamAngleDegrees==32&&rx.rc_smoothing_setpoint_cutoff==90&&rx.rc_smoothing_auto_factor_rpy==41);
    if(api>=47)assert(rx.rc_smoothing_throttle_cutoff==85&&rx.rc_smoothing_auto_factor_throttle==33);
    else assert(rx.rc_smoothing_feedforward_cutoff==85);
    for(auto v:bindInfo.UID)assert(v==0x33);
    assert(bindInfo.modelId==0x33);
    printf("MSP 1.%d: %d accepted payloads, exact byte consumption, expected fields, binding intact\n",api,seen);
  }
}
