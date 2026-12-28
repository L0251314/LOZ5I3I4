// SPDX-License-Identifier: GPL-2.0-or-later
  // ENTER on this overlay changes a local draft only. No MSP message is sent.
  bool numberVisible=false;
  char numberInput[12]{};
  enum InputKey {InputShow=10,InputSign,InputBack,InputClear,InputUse,InputCancel};
  bool canInput()const{
    const auto& e=st.selected;
    return (page==StationEdit||(page==StationSetting&&settingLoaded&&bf.spec.ready&&!bf.spec.choices))&&
      e.range.width&&e.range.hi-e.range.lo>=10&&!bf.busy()&&!bf.uncertain;
  }
  bool typedValue(int& num)const{
    return SettingSpec::number(numberInput,num)&&st.selected.range.ok(num);
  }
  void numberKey(int k){
    if(!canInput()){numberVisible=false;return;}
    if(k==InputShow){numberVisible=true;numberInput[0]=0;}
    else if(!numberVisible)return;
    else{
      int n=int(strlen(numberInput)),sign=numberInput[0]=='-';
      if(k==InputCancel)numberVisible=false;
      else if(k==InputUse){
        int v;if(!typedValue(v))return;
        if(page==StationEdit&&st.selected.action==EditFilterPair)filterDraft.hz[filterSide]=v;
        st.number=v;numberVisible=false;
      }else if(k==InputBack&&n)numberInput[n-1]=0;
      else if(k==InputClear)numberInput[0]=0;
      else if(k==InputSign&&st.selected.range.lo<0){
        if(sign)memmove(numberInput,numberInput+1,n);
        else if(n<=9){memmove(numberInput+1,numberInput,n+1);numberInput[0]='-';}
      }else if(k>=0&&k<=9){
        if(n==sign+1&&numberInput[sign]=='0')--n;
        if(n-sign<9){numberInput[n]=char('0'+k);numberInput[n+1]=0;}
      }
    }
    first=changed=true;
  }
  void numberPanel(){
    auto& e=st.selected;
    top("输入数值",page==StationSetting?"单项参数":"使用协议整数");
    box(20,79,363,300,panel,16);
    text(39,108,328,e.title,tw(e.title,19)>320?15:19,white);
    text(39,148,327,Fmt("原始值    %d",e.base),17,muted);
    box(38,178,327,67,ink,10);
    int v=0;bool ok=typedValue(v);
    text(54,211,294,*numberInput?numberInput:"输入协议整数",22,!*numberInput?muted:ok?primary:red,Right);
    text(39,281,328,Fmt("范围   %d  –  %d",e.range.lo,e.range.hi),17,muted);
    if(ok)text(39,333,328,display(e,v),22,primary);
    else text(39,333,328,*numberInput?"请检查允许范围":"确认后返回编辑页",17,*numberInput?amber:muted);
    for(int i=0;i<12;i++){
      int x=402+(i%3)*128,y=79+(i/3)*77;
      int k=i<9?i+1:i==9?InputSign:i==10?0:InputBack;
      btn(x,y,119,68,i==9?Fmt("+ / -"):i==11?Fmt("退格"):Fmt("%d",k),
          BfNumber,k,0,false,(i!=9||e.range.lo<0)&&(i!=11||*numberInput));
    }
    btn(20,397,174,60,"取消",BfNumber,InputCancel);
    btn(206,397,177,60,"清空",BfNumber,InputClear,0,false,*numberInput);
    btn(402,397,375,60,"使用该值",BfNumber,InputUse,0,true,ok);
  }
