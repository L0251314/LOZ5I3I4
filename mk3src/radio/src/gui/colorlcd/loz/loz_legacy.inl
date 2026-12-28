// SPDX-License-Identifier: GPL-2.0-or-later
// Canonical lookup names for BF APIs without MSP2_CLI_SETTING. Each points to
// a binary descriptor. No CLI text (or generic named SET) is transmitted.
// Names correspond to the five pinned releases' cli/settings.c entries.
struct LegacyName {
  const char* name;
  uint8_t group,key,off,width,part,first,last;
  bool available(int api)const{return api>=first&&api<=last;}
  int offset(const Block& a)const{
    if(key!=40&&key!=56)return off;
    // Never assume the battery ADC is the first sensor. Select by sensor ID.
    const int size=key==40?6:5;
    for(int i=2;i<a.n;i+=size+1){
      if(a.b(i)!=10)continue;
      return meterRow(a,key,i+off-2)==i?i+off-2:-1;
    }
    return -1;
  }
  bool paired()const{return (key==112&&off<9&&off%3==2)||(key==94&&off>=39&&off<=41);}
};
static const char* const legacyGroups[]={"PID 与前馈","陀螺仪与 RPM","D 项与偏航滤波","Rates 与油门","动力与控制","接收机与平滑","GPS 与导航","电池与电表","OSD 与提示","自稳与训练"};
static constexpr int legacyGroupCount=sizeof(legacyGroups)/sizeof(*legacyGroups);
static constexpr LegacyName legacyNames[]={
  {"p_roll",0,112,0,1,0,45,48},
  {"i_roll",0,112,1,1,0,45,48},
  {"d_roll",0,112,2,1,0,45,48},
  {"p_pitch",0,112,3,1,0,45,48},
  {"i_pitch",0,112,4,1,0,45,48},
  {"d_pitch",0,112,5,1,0,45,48},
  {"p_yaw",0,112,6,1,0,45,48},
  {"i_yaw",0,112,7,1,0,45,48},
  {"d_yaw",0,112,8,1,0,45,48},
  {"f_roll",0,94,32,2,0,45,48},
  {"f_pitch",0,94,34,2,0,45,48},
  {"f_yaw",0,94,36,2,0,45,48},
  {"d_min_roll",0,94,39,1,0,45,46},
  {"d_min_pitch",0,94,40,1,0,45,46},
  {"d_min_yaw",0,94,41,1,0,45,46},
  {"d_max_roll",0,94,39,1,0,47,48},
  {"d_max_pitch",0,94,40,1,0,47,48},
  {"d_max_yaw",0,94,41,1,0,47,48},
  {"d_max_gain",0,94,42,1,0,45,48},
  {"d_max_advance",0,94,43,1,0,45,48},
  {"feedforward_transition",0,94,8,1,0,45,48},
  {"feedforward_averaging",0,94,50,1,0,45,48},
  {"feedforward_smooth_factor",0,94,51,1,0,45,48},
  {"feedforward_boost",0,94,52,1,0,45,48},
  {"feedforward_max_rate_limit",0,94,53,1,0,45,48},
  {"feedforward_jitter_factor",0,94,54,1,0,45,48},
  {"gyro_lpf1_type",1,92,24,1,0,45,48},
  {"gyro_lpf1_static_hz",1,92,20,2,0,45,48},
  {"gyro_lpf1_dyn_min_hz",1,92,29,2,0,45,48},
  {"gyro_lpf1_dyn_max_hz",1,92,31,2,0,45,48},
  {"gyro_lpf2_type",1,92,25,1,0,45,48},
  {"gyro_lpf2_static_hz",1,92,22,2,0,45,48},
  {"gyro_notch1_hz",1,92,5,2,0,45,48},
  {"gyro_notch1_cutoff",1,92,7,2,0,45,48},
  {"gyro_notch2_hz",1,92,13,2,0,45,48},
  {"gyro_notch2_cutoff",1,92,15,2,0,45,48},
  {"dyn_notch_count",1,92,48,1,0,45,48},
  {"dyn_notch_q",1,92,39,2,0,45,48},
  {"dyn_notch_min_hz",1,92,41,2,0,45,48},
  {"dyn_notch_max_hz",1,92,45,2,0,45,48},
  {"rpm_filter_harmonics",1,92,43,1,0,45,48},
  {"rpm_filter_min_hz",1,92,44,1,0,45,48},
  {"rpm_filter_fade_range_hz",1,92,49,2,0,48,48},
  {"rpm_filter_q",1,92,51,2,0,48,48},
  {"dterm_lpf1_type",2,92,17,1,0,45,48},
  {"dterm_lpf1_static_hz",2,92,1,2,0,45,48},
  {"dterm_lpf1_dyn_min_hz",2,92,33,2,0,45,48},
  {"dterm_lpf1_dyn_max_hz",2,92,35,2,0,45,48},
  {"dterm_lpf1_dyn_expo",2,92,47,1,0,45,48},
  {"dterm_lpf2_type",2,92,28,1,0,45,48},
  {"dterm_lpf2_static_hz",2,92,26,2,0,45,48},
  {"dterm_notch_hz",2,92,9,2,0,45,48},
  {"dterm_notch_cutoff",2,92,11,2,0,45,48},
  {"yaw_lowpass_hz",2,92,3,2,0,45,48},
  {"rates_type",3,111,22,1,0,45,48},
  {"roll_rc_rate",3,111,0,1,0,45,48},
  {"pitch_rc_rate",3,111,12,1,0,45,48},
  {"yaw_rc_rate",3,111,11,1,0,45,48},
  {"roll_srate",3,111,2,1,0,45,48},
  {"pitch_srate",3,111,3,1,0,45,48},
  {"yaw_srate",3,111,4,1,0,45,48},
  {"roll_expo",3,111,1,1,0,45,48},
  {"pitch_expo",3,111,13,1,0,45,48},
  {"yaw_expo",3,111,10,1,0,45,48},
  {"roll_rate_limit",3,111,16,2,0,45,48},
  {"pitch_rate_limit",3,111,18,2,0,45,48},
  {"yaw_rate_limit",3,111,20,2,0,45,48},
  {"thr_mid",3,111,6,1,0,45,48},
  {"thr_expo",3,111,7,1,0,45,48},
  {"thr_hover",3,111,23,1,0,47,48},
  {"throttle_limit_type",3,111,14,1,0,45,48},
  {"throttle_limit_percent",3,111,15,1,0,45,48},
  {"anti_gravity_gain",4,94,21,2,0,45,48},
  {"iterm_rotation",4,94,25,1,0,45,48},
  {"iterm_relax",4,94,27,1,0,45,48},
  {"iterm_relax_type",4,94,28,1,0,45,48},
  {"iterm_relax_cutoff",4,94,46,1,0,45,48},
  {"throttle_boost",4,94,30,1,0,45,48},
  {"dyn_idle_min_rpm",4,94,49,1,0,45,48},
  {"vbat_sag_compensation",4,94,55,1,0,45,48},
  {"thrust_linear",4,94,56,1,0,45,48},
  {"motor_output_limit",4,94,47,1,0,45,48},
  {"tpa_mode",4,94,57,1,0,45,48},
  {"tpa_rate",4,94,58,1,0,45,48},
  {"tpa_breakpoint",4,94,59,2,0,45,48},
  {"acc_limit",4,94,13,2,0,45,48},
  {"acc_limit_yaw",4,94,15,2,0,45,48},
  {"motor_poles",4,131,7,1,0,45,48},
  {"fpv_mix_degrees",5,44,22,1,0,45,48},
  {"rc_smoothing",5,44,31,1,0,45,48},
  {"rc_smoothing_auto_factor",5,44,30,1,0,45,48},
  {"rc_smoothing_auto_factor_throttle",5,44,27,1,0,47,48},
  {"rc_smoothing_setpoint_cutoff",5,44,25,1,0,45,48},
  {"rc_smoothing_feedforward_cutoff",5,44,26,1,0,45,46},
  {"rc_smoothing_throttle_cutoff",5,44,26,1,0,47,48},
  {"deadband",5,125,0,1,0,45,48},
  {"yaw_deadband",5,125,1,1,0,45,48},
  {"rssi_channel",5,50,0,1,0,45,48},
  {"gps_provider",6,132,0,1,0,45,48},
  {"gps_sbas_mode",6,132,1,1,0,45,48},
  {"gps_auto_config",6,132,2,1,0,45,48},
  {"gps_auto_baud",6,132,3,1,0,45,48},
  {"gps_set_home_point_once",6,132,4,1,0,45,48},
  {"gps_ublox_use_galileo",6,132,5,1,0,45,48},
  {"bat_capacity",7,32,3,2,0,45,48},
  {"vbat_min_cell_voltage",7,32,7,2,0,45,48},
  {"vbat_max_cell_voltage",7,32,9,2,0,45,48},
  {"vbat_warning_cell_voltage",7,32,11,2,0,45,48},
  {"vbat_scale",7,56,4,1,0,45,48},
  {"vbat_divider",7,56,5,1,0,45,48},
  {"vbat_multiplier",7,56,6,1,0,45,48},
  {"ibata_scale",7,40,4,2,0,45,48},
  {"ibata_offset",7,40,6,2,0,45,48},
  {"osd_units",8,84,2,1,8,45,48},
  {"osd_rssi_alarm",8,84,3,1,8,45,48},
  {"osd_cap_alarm",8,84,4,2,8,45,48},
  {"osd_alt_alarm",8,84,8,2,8,45,48},
  {"beeper_dshot_beacon_tone",8,184,4,1,0,45,48},
  {"ledstrip_brightness",8,LedOptions,0,1,0,46,48},
  {"ledstrip_rainbow_delta",8,LedOptions,1,2,0,46,48},
  {"ledstrip_rainbow_freq",8,LedOptions,3,2,0,46,48},
  {"angle_level_strength",9,112,9,1,0,45,45},
  {"angle_p_gain",9,112,9,1,0,46,48},
  {"horizon_level_strength",9,112,10,1,0,45,48},
  {"horizon_transition",9,112,11,1,0,45,45},
  {"horizon_limit_sticks",9,112,11,1,0,46,48},
  {"level_limit",9,94,17,1,0,45,45},
  {"angle_limit",9,94,17,1,0,46,48},
  {"acro_trainer_angle_limit",9,94,31,1,0,45,48},
};
static constexpr int legacyNameCount=sizeof(legacyNames)/sizeof(*legacyNames);
static const char* const legacyCommon[]={
  "p_roll",
  "p_pitch",
  "p_yaw",
  "gyro_lpf1_type",
  "gyro_lpf1_static_hz",
  "gyro_lpf2_static_hz",
  "dterm_lpf1_static_hz",
  "dyn_notch_count",
  "rpm_filter_harmonics",
  "motor_output_limit",
  "rates_type",
  "thr_expo",
  "deadband",
  "fpv_mix_degrees",
  "bat_capacity",
  "osd_rssi_alarm",
  "gps_provider",
  "motor_poles"
};
inline const LegacyName* legacyFind(const char* name,int api){
  if(!validKey(name))return nullptr;
  for(const auto& x:legacyNames)if(x.available(api)&&!strcmp(name,x.name))return &x;
  return nullptr;
}
inline int legacyCount(int group,int api){
  int n=0;
  for(const auto& x:legacyNames)if(x.available(api)&&(group<0||x.group==group))++n;
  return n;
}

// 1.49 can still use the explicitly verified binary layout for these fields.
// Resolve by exact name, then use the device's actual 1.49 lengths and bounds.
inline const LegacyName* indexed49(const char* name){
  return allowedName(name)?legacyFind(name,48):nullptr;
}
inline bool requireBlock(const LegacyName* f){
  if(!f)return false;
  return f->paired()||f->key==32||f->key==40||f->key==56||
     (f->key==111&&f->off==22)||
     (f->key==92&&(FilterPair::find(f->off)>=0||f->off==41||f->off==45));
}
