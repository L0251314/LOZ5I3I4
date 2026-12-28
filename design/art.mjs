// SPDX-License-Identifier: GPL-2.0-or-later
// Compile artwork into LVGL 8 RGB565+A8 and tintable alpha masks.
// Artwork is rasterised once at build time. No browser or PNG decoder runs on the radio.
import fs from 'node:fs'
import path from 'node:path'
import {fileURLToPath} from 'node:url'
import {createRequire} from 'node:module'
const here=path.dirname(fileURLToPath(import.meta.url))
process.chdir(here)
const require=createRequire(import.meta.url)
const {chromium}=require(process.env.LOZ_PLAYWRIGHT || 'playwright-core')
const dest='../mk3src/radio/src/gui/colorlcd/loz/'
const icons={
 alert:'M3 18h18l-2-3V9a7 7 0 0 0-14 0v6zM10 21q2 2 4 0M12 1v1',
 vibrate:'M8 4h8v16H8z M4 6Q1 12 4 18M20 6q3 6 0 12',
 switches:'M6 3h12a4 4 0 0 1 0 8H6a4 4 0 0 1 0-8M6 6.7h.1 M6 14h12a4 4 0 0 1 0 8H6a4 4 0 0 1 0-8M18 18h.1',
 calib:'M3 12a9 9 0 1 1 18 0 9 9 0 1 1-18 0M12 1v5 M12 18v5 M1 12h5 M18 12h5 M9 12a3 3 0 1 0 6 0 3 3 0 1 0-6 0',
 sun:'M12 7a5 5 0 1 1 0 10 5 5 0 0 1 0-10 M12 1v2m0 18v2M1 12h2m18 0h2M4 4l2 2m12 12 2 2M4 20l2-2M18 6l2-2',
 speaker:'M3 9h4l5-4v14l-5-4H3z M16 8q4 4 0 8 M19 5q7 7 0 14',
 home:'M3 10l9-7 9 7v10H3z M10 20v-7h4v7',
 box:'M12 2l10 5v10l-10 5-10-5V7zM2 7l10 5 10-5M12 12v10M7 4.5l10 5',
 tune:'M2 6h7m4 0h9M2 18h12m4 0h4M2 12h3m4 0h13M9 4h4v4H9zm-4 6h4v4H5zm9 6h4v4h-4z',
 gauge:'M3 18a10 10 0 1 1 18 0z M12 14l5-6 M6 12h1 M11 7h1',
 radio:'M6 5h12q3 0 4 13l-2 2-5-4H9l-5 4-2-2Q3 5 6 5zM6 10h5m-2.5-2.5v5m7.5-3h.4m2 2h.2',
 power:'M4 6H19v12H4zM22 10v4M11 8l-2 4h5l-2 4',
 chip:'M5 5h14v14H5zM9 9h6v6H9zM9 2v3m6-3v3M9 19v3m6-3v3M2 9h3m-3 6h3m14-6h3m-3 6h3',
 chart:'M2 20h20M5 16v-4m5 4V6m5 10V9m5 7V3',
 signal:'M2 9a15 15 0 0 1 20 0M5 13a10 10 0 0 1 14 0m-11 4a6 6 0 0 1 8 0m-4 3h.1',
 activity:'M2 12h5l3-9 4 18 3-9h5',
 clock:'M9 2h6m-3 0v3m7 1 2 2M12 9v5l3 1M4 13a8 8 0 1 0 16 0 8 8 0 1 0-16 0',
 folder:'M2 5h8l2 2h10v13H2zM2 10h20',
 arrow:'M5 12h14m-6-6 6 6-6 6',
 back:'M20 12H4l7-7m-7 7 7 7',
 down:'M5 9l7 7 7-7',
 tools:'M3 6l3-3 15 15-3 3zM4 21l-1-4 5-5m5-5 4-4 4 4-4 4M6 18l5-5',
 flash:'M6 2h9l4 4v16H5V2zM9 5v4m3-4v4m3-3v3M8 14h8v5H8z',
 star:'M12 2l3 6 7 1-5 5 1 7-6-3-6 3 1-7-5-5 7-1z',
 screen:'M3 4h18v13H3zM8 21h8m-4-4v4',
 gps:'M3 10L21 3l-7 18-3-8z',
 grid:'M3 3h7v7H3zm11 0h7v7h-7zM3 14h7v7H3zm11 0h7v7h-7z',
 info:'M12 7h.1M11 11h1v6m-2 0h4M2 12a10 10 0 1 0 20 0 10 10 0 1 0-20 0',
 layers:'M2 8l10-5 10 5-10 5zM2 12l10 5 10-5M2 16l10 5 10-5',
 quad:'M5 5l14 14M5 19 19 5 M2 5a3 3 0 1 0 6 0 3 3 0 1 0-6 0m14 0a3 3 0 1 0 6 0 3 3 0 1 0-6 0M2 19a3 3 0 1 0 6 0 3 3 0 1 0-6 0m14 0a3 3 0 1 0 6 0 3 3 0 1 0-6 0',
 filter:'M2 4h20l-8 10v5l-4 2v-7z',
 stop:'M5 5h14v14H5z',
 link:'M10 7l3-3a5 5 0 0 1 7 7l-3 3M14 17l-3 3a5 5 0 0 1-7-7l3-3m1 6 8-8',
}

Object.assign(icons,{
 dot:'M5 12a7 7 0 1 1 14 0a7 7 0 1 1-14 0 M12 12h.1',
 next:'M9 5l7 7-7 7',prev:'M15 5l-7 7 7 7',
 more:'M4 12h.1m7.9 0h.1m7.9 0h.1',
 edit:'M4 16L17 3l4 4L8 20l-5 1zM14 6l4 4M14 20h7',
 ok:'M3 13l6 6L21 5',
 save:'M4 3h13l4 4v14H3V3h1zm3 0v7h9V3m-9 18v-7h10v7',
 lock:'M5 10h14v11H5zM8 10V7a4 4 0 1 1 8 0v3m-4 4v3',
 menu:'M3 6h18M3 12h18M3 18h18',
 play:'M6 4l14 8-14 8z',
 refresh:'M20 6v6h-6M4 18v-6h6M19 10a7 7 0 0 0-13-2m-1 6a7 7 0 0 0 13 2',
 warn:'M10 4q2-3 4 0l8 14q1 3-2 3H4q-3 0-2-3zM12 9v5m0 3h.1',
 clock:'M3 12a9 9 0 1 1 18 0 9 9 0 1 1-18 0M12 6v6l4 2',
 stopwatch:'M4 14a8 8 0 1 1 16 0 8 8 0 1 1-16 0 M10 2h4m-2 0v4m5 1 2-2 M12 14l3-4',
 code:'M7 6L1.5 12 7 18M17 6l5.5 6-5.5 6M14 3 10 21',
 cmd:'M3 6l7 6-7 6 M12 18h9',
 scripts:'M2 5h20v14H2zM6 9l3 3-3 3m6 0h5',
 palette:'M12 3a9 9 0 1 0 0 18q3 0 2-3t3-3h2c6-2 1-12-7-12zM6 11h.1M10 7h.1M15 8h.1M9 16h.1',
 minus:'M4 12h16', plus:'M4 12h16M12 4v16',close:'M5 5l14 14M5 19 19 5',
 gear:'M9 4l1-2h4l1 2 3 1 2 0 2 4-2 2v2l2 2-2 4h-2l-3 1-1 2h-4l-1-2-3-1H4l-2-4 2-2v-2L2 9l2-4h2zM8.5 12a3.5 3.5 0 1 0 7 0 3.5 3.5 0 1 0-7 0',
 pin:'M8 3h8v3l-1 1 1 5 3 2v2H5v-2l3-2 1-5-1-1z M12 16v6',
 battery:'M3 6h16v12H3z M22 10v4M7 10v4m4-4v4m4-4v4',
 shield:'M3 5l9-3 9 3v7q-1 6-9 10-8-4-9-10z M8 12l3 3 5-6',
 location:'M5 10a7 7 0 1 1 14 0q0 5-7 12-7-7-7-12 M9.5 10a2.5 2.5 0 1 1 5 0a2.5 2.5 0 1 1-5 0',
 speed:'M2 6h14M2 12h8M2 18h4M10 22l12-12-7-1 1-7-9 14h7z',
 compass:'M3 12a9 9 0 1 1 18 0 9 9 0 1 1-18 0M8 16l2-6 6-2-2 6z',
 sat:'M10 7l7 7-4 4-7-7z M4 3l4 4-2 2-4-4z M17 16l5 4-2 2-4-4zM15 8l4-4M2 15a7 7 0 0 0 7 7M3 19l2 2',
 list:'M3 5l2 2 3-4M3 12l2 2 3-4M3 19l2 2 3-4M12 6h9m-9 7h9m-9 7h9',
 ports:'M4 6h16l2 12H2zM7 11h.1m4.9 0h.1m4.9 0h.1M9 14h.1m4.9 0h.1',
 osd:'M3 9V4h6m6 0h6v5M3 15v5h6m6 0h6v-5M8 12h8m-4-4v8',
 plane:'M2 12l20-9-9 19-2-8zM11 14 22 3',
 antenna:'M12 9a2 2 0 1 0 .1 0M12 13v8 M7 7a6 6 0 0 0 0 8 M17 7a6 6 0 0 1 0 8M4 4a10 10 0 0 0 0 14 M20 4a10 10 0 0 1 0 14',
 usb:'M5 5v4q0 2 3 2h8q3 0 3-2V6M12 3v14M10 5l2-3 2 3M3 3h4v3H3zm14 1h4v3h-4zM10 19a2 2 0 1 1 4 0 2 2 0 1 1-4 0',
 bf:'M2 4l8 3 2 6 2-6 8-3-3 10-7 6-7-6zM6 9l1 3 2 1m9-4-1 3-2 1',
 card:'M5 3h10l5 5v13H5z M8 4v5m4-5v5m4-3v3M9 16h7',
 people:'M8 7a4 4 0 1 0 8 0 4 4 0 1 0-8 0M4 20a8 6 0 0 1 16 0z',
 image:'M3 4h18v16H3z M3 16l6-6 4 4 2-2 6 6M15 8h.1',
});
const svg=(w,h,body,view='0 0 '+w+' '+h)=>'data:image/svg+xml;base64,'+Buffer.from('<svg xmlns="http://www.w3.org/2000/svg" width="'+w+'" height="'+h+'" viewBox="'+view+'">'+body+'</svg>').toString('base64')
// A fast, angular logotype. Top and foot bars make both capital I glyphs clear.
const letters=[
 'M0 0h6v15h12v5H0z',
 'M5 0h16v15l-5 5H0V5zM6 5v10h9V5z',
 'M0 0h21v5L9 15h12v5H0v-5L12 5H0z',
 'M0 0h20v5H6v3h15v8l-4 4H0v-5h15v-3H0z',
 'M0 0h14v5h-4v10h4v5H0v-5h4V5H0z',
 'M0 0h17l4 4v4l-2 2 2 2v4l-4 4H0v-5h15v-3H4V8h11V5H0z',
 null,
 'M5 0h7L6 11h8V5h6v6h3v5h-3v4h-6v-4H0v-5z'
]
const word='<g fill="white" fill-rule="evenodd" transform="translate(5 1) skewX(-13)">'+letters.map((d,i)=>'<path transform="translate('+[0,20,43,66,89,105,128,144][i]+')" d="'+(d||letters[4])+'"/>').join('')+'</g>'
const crest='<path fill="white" d="M1 20L11 2h7L10 16h10l-3 5H1zM21 2h17L24 16h8l-3 5H15L29 7h-11z"/>'
const browser=await chromium.launch({headless:true,executablePath:process.env.LOZ_BROWSER||'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe'})
try{
const page=await browser.newPage()
let stream='// Generated by design/art.mjs. LVGL 8, LE RGB565+A8 and A8.\n', count=0
async function make(name,w,h,type,url,style='normal'){
 const data=await page.evaluate(async({w,h,type,url,style})=>{
   const canvas=document.createElement('canvas')
   canvas.width=w; canvas.height=h
   const c=canvas.getContext('2d',{willReadFrequently:true})
   c.imageSmoothingQuality='high'
   if(style==='thumb'){
     c.fillStyle='#151a22';c.fillRect(0,0,w,h)
     c.strokeStyle='#262c35';c.lineWidth=1
     for(let i=-60;i<290;i+=12){c.beginPath();c.moveTo(i,0);c.lineTo(i-52,h);c.stroke()}
   }
   if(url){
     const im=new Image();im.src=url;await im.decode()
     const scale=Math.min(w/im.width,h/im.height)
     c.drawImage(im,(w-im.width*scale)/2,(h-im.height*scale)/2,im.width*scale,im.height*scale)
   }
   if(style==='wake'){
     // The original boot screen's two warm pools and 60 fine contour lines.
     function pool(x,y,rx,ry,a){
       c.save();c.translate(x,y);c.scale(rx,ry)
       const g=c.createRadialGradient(0,0,0,0,0,1)
       g.addColorStop(0,'rgba(255,255,255,'+a+')');g.addColorStop(1,'rgba(255,255,255,0)')
       c.fillStyle=g;c.fillRect(-1,-1,2,2);c.restore()
     }
     pool(.96*w,.89*h,.64*w,.66*h,.46);pool(.12*w,0,.46*w,.44*h,.22)
     for(let i=0;i<60;i++){
       c.beginPath();c.moveTo(-30,305+i*3)
       c.bezierCurveTo(230,488-i*2,704,303+i*5,850,-115+i*4)
       c.strokeStyle='rgba(255,255,255,'+((.11+.5*(i%7)/7)*(i%5?1:1.43))+')'
       c.lineWidth=i%3===0?1.4:.55;c.stroke()
     }
   }
   if(style==='halo'){
     c.save()
     c.scale(w/2,h/2)
     const g=c.createRadialGradient(1,1,0,1,1,1)
     g.addColorStop(0,'#fff');g.addColorStop(.42,'#ffffff9c');g.addColorStop(1,'#ffffff00')
     c.fillStyle=g;c.fillRect(0,0,2,2)
     c.restore()
   }
   if(style==='lines'){
     c.save();c.translate(w/2,h/2);c.rotate(-.34);c.scale(1,.73)
     for(let j=0;j<25;j++){
       let s=55+j*8
       c.beginPath()
       for(let i=0;i<=360;i+=2){
         const a=i*Math.PI/180,r=s*(1+.075*Math.sin(3*a+j/17)+.06*Math.cos(2*a)+.032*Math.sin(5*a+2))
         c.lineTo(Math.cos(a)*r,Math.sin(a)*r)
       }
       c.closePath();c.strokeStyle='rgba(255,255,255,'+(.7+.22*Math.sin(j*2.3))+')';c.lineWidth=1;c.stroke()
     }
     c.restore();c.globalCompositeOperation='destination-in'
     const g=c.createRadialGradient(w*.41,h*.5,24,w*.5,h*.5,w*.5);g.addColorStop(0,'#fff');g.addColorStop(.6,'#ffffffec');g.addColorStop(1,'#ffffff00')
     c.fillStyle=g;c.fillRect(0,0,w,h)
     let v=c.createLinearGradient(0,0,0,h);v.addColorStop(0,'#ffffff00');v.addColorStop(.19,'#fff');v.addColorStop(.8,'#fff');v.addColorStop(1,'#ffffff00')
     c.fillStyle=v;c.fillRect(0,0,w,h)
   }
   const raw=c.getImageData(0,0,w,h).data
   let str=''
   for(let i=0;i<raw.length;i+=4){
     if(type!=='mask'){
       const a=((raw[i]>>3)<<11)|((raw[i+1]>>2)<<5)|(raw[i+2]>>3)
       str+=String.fromCharCode(a&255,a>>8)
     }
     if(type!=='rgb'){
       // Dither only the generated boot mask. LVGL uses 5-bit opacity
       // steps in RGB565 mode. Stochastic rounding dissolves hard rings.
       let a=raw[i+3]
       if(style==='wake' && a>0 && a<255){
         const x=(i/4)%w,y=Math.floor(i/(4*w))
         const threshold=(52.982*(((x*.06711056+y*.00583715)%1)))%1
         a=Math.max(0,Math.min(255,a+Math.round((threshold-.5)*9)))
       }
       str+=String.fromCharCode(a)
     }
   }
   return btoa(str)
 },{w,h,type,url,style})
 const bytes=Buffer.from(data,'base64')
 if(!bytes.some(n=>n))throw Error(name+' empty')
 count+=bytes.length
 function fmt(arr,n){const s=[];for(let i=0;i<arr.length;i+=n)s.push(arr.slice(i,i+n).join(',')+',');return s.join('\n')}
 if(type==='rgb'){
   let a=[]
   for(let i=0;i<bytes.length;i+=2)a.push(bytes.readUInt16LE(i))
   fs.writeFileSync(dest+'thumbnail.inc','// Generated at build time by design/art.mjs\nstatic const uint16_t lozThumbnail[]={\n'+fmt(a,24)+'\n};\n')
 }else {
   const nameId='art_'+name
   let a=[]
   for(let i=0;i<bytes.length;i+=96)a.push('"'+bytes.subarray(i,i+96).toString('hex').replace(/(..)/g,'\\x$1')+'"')
   stream+='alignas(4) static const char '+nameId+'[]=\n'+a.join('\n')+';\n'
   stream+='static const lv_img_dsc_t img_'+name+'=artImage('+nameId+','+w+','+h+',LV_IMG_CF_'+(type==='mask'?'ALPHA_8BIT':'TRUE_COLOR_ALPHA')+');\n'
 }
}
const keys=Object.keys(icons)
for(let size of [18,24,30]){
 for(const name of keys){
   let markup='<path fill="none" stroke="white" stroke-linecap="round" stroke-linejoin="round" stroke-width="'+(size===18?2:1.7)+'" d="'+icons[name]+'"/>'
   await make(name+size,size,size,'mask',svg(size,size,markup,'0 0 24 24'))
 }
 stream+='static const lv_img_dsc_t* const symbols'+size+'[]={'+keys.map(n=>'&img_'+n+size).join(',')+'};\n'
}
stream+='enum class Icon { '+keys.map(n=>'i_'+n).join(',')+' };\n'
for(const [n,w,h] of [['word',145,19],['splash',374,48],['small',106,14]])await make(n,w,h,'mask',svg(w,h,word,'0 0 173 22'))
await make('crest',40,23,'mask',svg(40,23,crest))
await make('emblem',98,56,'mask',svg(98,56,crest,'0 0 40 23'))
await make('wake',800,480,'mask',null,'wake')
await make('shadow',328,56,'mask',null,'halo')
await make('glow',460,296,'mask',null,'halo')
await make('iso',472,305,'mask',null,'lines')
let names=['freestyle','race','whoop','cine']
for(let i=0;i<names.length;i++){
 const url='data:image/png;base64,'+fs.readFileSync('models/'+names[i]+'.png').toString('base64')
 await make('model'+i,422,240,'image',url)
 await make('mini'+i,175,103,'image',url)
 if(!i)await make('card',252,102,'rgb',url,'thumb')
}
for(let mode of ['model','mini'])stream+='static const lv_img_dsc_t* const '+mode+'s[]={'+names.map((_,i)=>'&img_'+mode+i).join(',')+'};\n'
fs.writeFileSync(dest+'art.inc',stream)
console.log('Art compiled',keys.length,'symbols x 3,',names.length,'airframes x 2,',count,'flash bytes')
}finally{await browser.close()}
