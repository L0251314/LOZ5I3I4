// SPDX-License-Identifier: GPL-2.0-or-later
// Analytic, positive-stick response display. Angle limiter applied per axis.
// Quick rates without an exposed quickRatesRcExpo flag are displayed as estimates.
#pragma once
#include <math.h>
#include "loz_msp.h"
namespace loz {
inline int axisRc(int axis){return axis==0?0:axis==1?12:11;}
inline int axisExpo(int axis){return axis==0?1:axis==1?13:10;}
inline float rateCurve(const Block& a,int axis,float x,bool quickExpo=false){
  if(axis<0||axis>=3||a.n<23||a.b(22)>4||x>1||x<0)return 0;
  float rc=a.b(axisRc(axis)),peak=a.b(axis+2),exp=a.b(axisExpo(axis))*.01f;
  float cubic=x*(1-exp+exp*x*x),y=0;
  switch(a.b(22)){
    case 0:{
      rc*=.01f;if(rc>2)rc+=14.54f*(rc-2);
      y=200*rc*x*(1-exp+x*x*x*exp)/fmaxf(.01f,1-x*peak*.01f);break;
    }
    case 1:y=10*rc*cubic*(1+x*peak*.01f);break;
    case 2:y=2*rc*cubic/fmaxf(.01f,1-x*peak*.01f);break;
    case 3:y=10*(rc*x+fmaxf(peak-rc,0)*x*x*(1-exp+x*x*x*x*exp));break;
    case 4:{
      float m=fmaxf(peak*10,rc*2);
      if(m>0&&rc>0)y=(quickExpo?cubic:x)*rc*2/fmaxf(.01f,1-(quickExpo?x:cubic)*(1-rc*2/m));
      break;
    }
  }
  return fminf(float(a.w(16+axis*2)),fmaxf(0,y));
}
}
