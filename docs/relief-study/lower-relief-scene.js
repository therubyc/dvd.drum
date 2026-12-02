// One physical assembly. Sizes are world units, shared by geometry and marking.
const assembly={width:720,height:280};
const allReadout={x:598,y:146,w:83,h:26,type:'all'};
const knobCenter=[allReadout.x+allReadout.w/2,218];
const modules=[
  {x:23,y:22,w:404,h:231},
  {x:436,y:22,w:261,h:102},
  {x:436,y:134,w:261,h:119}
];
const wells=[
  {x:38,y:56,w:127,h:65,type:'main'}, {x:38,y:130,w:127,h:41,type:'value'},
  {x:38,y:179,w:127,h:60,type:'play'},
  ...Array.from({length:8},(_,i)=>({x:175+i%4*59,y:56+Math.floor(i/4)*96,w:53,h:86,type:'tile',i})),
  {x:449,y:53,w:133,h:58,type:'morph'},
  {x:449,y:166,w:104,h:70,type:'twist'},
  {x:563,y:166,w:18,h:73,type:'ribbon'},
  allReadout
];
const keys=[
  {x:591,y:54,w:45,h:15,text:'SOUND',on:true},{x:641,y:54,w:43,h:15,text:'PLAY'},
  ...Array.from({length:4},(_,i)=>({x:591+i*24,y:74,w:21,h:14,text:'ABCD'[i]})),
  {x:591,y:94,w:45,h:15,text:'REC'},{x:641,y:94,w:43,h:15,text:'2 BARS'},
  ...['VOICE','FX','CHAIN','MOD','PATCH'].map((text,i)=>({x:175+i*47,y:242,w:43,h:9,text,on:i===0}))
];
const bolts = [[32,32],[417,242],[445,32],[688,115],[445,144],[688,244]];
const sd=(x,y,r,corner)=>block(x,y,r.x+r.w/2,r.y+r.h/2,r.w/2,r.h/2,corner);
function surface(x,y,knobOn=true) {
  const d=block(x,y,360,140,352,128,9);
  if(d>0)return [0,0];
  const base=5+clamp(-d*.82,0,6);
  let z=base,m=2;
  const panel=modules.find(r=>sd(x,y,r,6)<0);
  if(panel){
    z+=2+clamp(-sd(x,y,panel,6)*1.25,0,5);
    m=1;
    const well=wells.find(r=>sd(x,y,r,3)<0);
    if(well){
      const edge=sd(x,y,well,3);
      const light=well.type==='tile'||well.type==='play';
      z-=clamp(-edge*(light?.82:1.35),0,light?3.5:9);
      m=edge < (light?-2.5:-3) ? (light?9:3) : 6;
    }
    const key=keys.find(r=>sd(x,y,r,1.8)<0);
    if(key){
      const edge=sd(x,y,key,1.8);
      z+=1.3+clamp(-edge*1.45,0,3.8);
      m=key.on?4:5;
    }
  }
  if(knobOn){
    const original=referenceKnob(x-knobCenter[0]+294,y-knobCenter[1]+81,z,m);
    if(original)m=original[1],z=original[0];
  }
  if(screwAt(x,y)){
    const [bx,by]=bolts.find(([bx,by])=>Math.abs(x-bx)<7&&Math.abs(y-by)<7);
    z+=1.4+clamp(4.9-Math.hypot(x-bx,y-by),0,4)*.64;
    m=8;
  }
  return [z,m];
}
function signalInk(px,py,x,y,k,bg) {
  const r=wells.find(a=>sd(px,py,a,3)<-3);
  if(!r)return bg;
  const u=(px-r.x)/r.w,v=(py-r.y)/r.h;
  const light=r.type==='tile'||r.type==='play';
  const ink=light?[44,46,37]:[205,208,184];
  const dot=light?[184,187,172]:[65,69,55];
  const red=[211,43,33];
  if(v>.25&&((Math.floor(px)%10===0&&y%2===0)||(Math.floor(py)%8===0&&x%2===0)))bg=dot;
  if(r.type==='all'){
    const unit=1.68;
    return numberInk(px,py,r.x+r.w-7-23*unit,r.y+8,'100%',unit)?[245,239,220]:bg;
  }
  if(r.type==='value')return numberInk(px,py,r.x+8,r.y+8,'78',3.3)?[245,239,220]:bg;
  if(r.type==='morph'||r.type==='play'){
    const d=Math.hypot((u-.59)*1.7,v-.58);
    if(Math.abs(u-.5)<.004&&y%3<2||Math.abs(v-.56)<.012&&x%3<2)bg=ink;
    if(r.type==='morph'&&d>.17&&d<.39&&Math.abs(d%.09-.045)<.013&&bayRaster(x,y)<.68)bg=ink;
    if(Math.abs(u-.59)<.022&&Math.abs(v-.58)<.045)bg=red;
  } else if(r.type==='tile'){
    if(v>.25&&v<.87&&u>.11&&u<.91){
      const g=(u-.11)/.80;
      const f=[
        .54+Math.sin(g*5.2*Math.PI)*.17,                   // pitch
        .79-.48*Math.exp(-g*5.5),                          // decay
        .41+.28*(1-Math.exp(-g*4.4)),                      // pitch bend
        .78-.39*Math.exp(-g*5.2),                          // bend time
        .72-.32/(1+Math.exp(-(g-.57)*10)),                 // hold
        .53-.23*Math.tanh((g-.50)*5),                      // drive
        .52+Math.sin(g*13.8)*Math.exp(-g*1.35)*.20,        // transient
        g<.62?.38+g*.25:.535+(g-.62)*.66                  // tone
      ][r.i];
      if(r.i===3&&Math.abs(g-.68)<.017&&v>.29&&v<.79)return red;
      if(r.i===6&&g<.085&&Math.abs(v-.52)<.075)return red;
      if(r.i===7&&Math.abs(g-.62)<.014&&v>.30&&v<.85)return red;
      if(Math.abs(v-f)<Math.max(.018,k/r.h))return r.i===0||r.i===5?red:ink;
      if((r.i===1||r.i===7)&&v>f&&v<.80&&bayRaster(x,y)<.43)return ink;
      if(r.i===5&&Math.abs(v-.53)<.006&&x%4<2)bg=dot;
      if(v>.80&&v<.822)return dot;
    }
  } else if(r.type==='main'){
    if(u<.36&&v>.25){
      const d=Math.hypot((u-.22)*1.8,v-.61);
      if(d>.11&&d<.39&&Math.abs(d%.125-.0625)<.022&&bayRaster(x,y)<.79)bg=ink;
    }
    const f=.85-.61*Math.exp(-(u-.40)*5.5);
    if(u>.39&&Math.abs(v-f)<.017)bg=red;
    else if(u>.39&&v>f&&v<.88&&bayRaster(x,y)<.40)bg=dot;
  } else if(r.type==='twist'){
    const col=Math.floor(u*2),row=Math.floor(v*3),cell=u*2-col;
    if(cell>.10&&cell<.17&&Math.abs((v*3)%1-.55)<.15)bg=col===0&&row===2?red:ink;
    if(Math.abs(u-.5)<.004||Math.abs((v*3)%1)<.05)bg=dot;
  } else if(r.type==='ribbon'&&v>.49&&bayRaster(x,y)<.5){
    bg=ink;
  }
  return bg;
}
function bayRaster(x,y){return raster('bayer',x,y);}
const labels=[
  [49,40,'EDIT · 01 KICK','title'],[456,40,'MORPH','title'],[456,150,'TWIST','title'],
  [47,63,'VOICE SHAPE','left lit'],[86,153,'BEND','left lit'],
  [47,188,'PLAYFIELD','left'],[457,61,'SCENE A','left lit'],[546,61,'B','lit'],
  faceStamp(allReadout,8,14,'ALL','left lit',7,19),

  ...['FILL','SHATTER','RATCHET','GHOST','DROP','MADNESS'].map((t,i)=>
    faceStamp(wells.find(r=>r.type==='twist'),12+Math.floor(i/3)*51,11+(i%3)*23,t,'left lit',5.9,37)),
  ...wells.filter(r=>r.type==='tile').flatMap((r,i)=>[
    faceStamp(r,6,9,['PITCH','DECAY','BEND','TIMING','HOLD','DRIVE','CLICK','TONE'][i],'left',6.3,30),
    faceStamp(r,r.w-6,9,['39','60','78','68','50','30','10','48'][i],'right',6.3,12),
  ]),
  ...keys.map(r=>[r.x+r.w/2,r.y+r.h/2,r.text,r.on?'lit':''])
];
function faceStamp(rect,dx,dy,text,kind,size,max) {
  return [rect.x+dx,rect.y+dy,text,kind,size,max];
}
function stampLabels() {
  const pane=document.getElementById('legends');
  for(const [x,y,text,kind,size,max] of labels){
    const node=document.createElement('span');
    node.className='stamp '+kind;
    node.textContent=text;
    node.dataset.point=x+','+y;
    if(size)node.dataset.size=size;
    if(max)node.dataset.max=max;
    pane.appendChild(node);
  }
}
function seatLabels(cos,sin) {
  const middle=assembly.height/2;
  for(const label of document.querySelectorAll('.stamp')){
    const [x,y]=label.dataset.point.split(',').map(Number),[z]=surface(x,y);
    label.style.left=x/assembly.width*100+'%';
    label.style.top=(middle+(y-middle)*cos-z*sin)/assembly.height*100+'%';
    label.style.setProperty('--tilt',Math.atan2(sin,cos)+'rad');
    if(label.dataset.size)label.style.fontSize=Number(label.dataset.size)/assembly.width*100+'cqw';
    if(label.dataset.max)label.style.maxWidth=Number(label.dataset.max)/assembly.width*100+'cqw';
  }
}

const numberGlyphs={
  '0':['01110','10001','10001','10001','10001','10001','01110'],
  '1':['00100','01100','00100','00100','00100','00100','01110'],
  '7':['11111','00001','00010','00100','00100','01000','01000'],
  '8':['01110','10001','10001','01110','10001','10001','01110'],
  '%':['11001','11010','00010','00100','01000','01011','10011']
};
function numberInk(px,py,left,top,text,unit){
  const x=Math.floor((px-left)/unit), y=Math.floor((py-top)/unit);
  return x>=0&&y>=0&&y<7&&numberGlyphs[text[Math.floor(x/6)]]?.[y][x%6]==='1';
}
