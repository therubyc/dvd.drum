const assembly={width:720,height:280};
const knobCenter=[-150,-150]; // the shared frame renderer needs no knob for a voice bank
const query=new URLSearchParams(location.search);
const fullRack=query.has('rack');
const sample=query.has('sample');
const catalog=[
  {name:'A · BOTTOM',range:'C1–D#1',color:[170,85,0],voices:[['KICK','ring'],['PULSE','rails'],['SUB','swell'],['SNARE','mesh']]},
  {name:'B · SKIN',range:'E1–G1',color:[170,0,170],voices:[['CLAP','burst'],['TOM','rings'],['CONGA','bend'],['TABLA','nodes']]},
  {name:'C · HATS + CYM',range:'G#1–B1',color:[0,139,145],voices:[['HAT','hatch'],['OPEN','fan'],['RIDE','ripple'],['CRASH','spray']]},
  {name:'D · METAL + BITS',range:'C2–D#2',color:[0,128,26],voices:[['CHINA','cross'],['BELL','ladder'],['CHIP','steps'],['PING','ping']]}
];
const banks=fullRack?catalog:[catalog[1]];
const layout=banks.map((bank,i)=>{
  const width=fullRack?163:676;
  return {...bank,x:22+i*(width+8),y:24,w:width,h:231};
});
const channelInset=fullRack?7:19;
const channels=layout.flatMap((bank,bankId)=>bank.voices.map(([name,shape],i)=>{
  const width=(bank.w-2*channelInset)/4;
  return {x:bank.x+channelInset+i*width,y:56,w:width-1,h:144,name,shape,bankId,index:bankId*4+i};
}));
const wells=layout.flatMap((bank,i)=>[
  {x:bank.x+channelInset+1,y:86,w:bank.w-2*channelInset-3,h:20,type:'pipe',bankId:i},
  {x:bank.x+channelInset+1,y:200,w:bank.w-2*channelInset-3,h:40,type:'signal',bankId:i}
]);
wells.push(...channels.map(r=>({x:r.x+2,y:112,w:r.w-3,h:34,type:'icon',channel:r,bankId:r.bankId})));
const parameterSpecs=[
  {id:'pitch',label:'PITCH',short:'PIT',min:-24,max:24,initial:0},
  {id:'decay',label:'DECAY',short:'DEC',min:10,max:100,initial:58},
  {id:'volume',label:'VOLUME',short:'VOL',min:0,max:100,initial:80}
];
const params=channels.map((_,i)=>({pitch:0,decay:58+(i%4)*5,volume:80}));
const parameterRows=channels.flatMap((voice)=>parameterSpecs.map((param,i)=>({
  x:voice.x+3,y:151+i*15,w:voice.w-5,h:12,voice,param
})));
wells.push(...parameterRows.map(rect=>({...rect,type:'parameter'})));
const bolts=layout.flatMap(bank=>[[bank.x+8,33],[bank.x+bank.w-8,243]]);
const sd=(x,y,r,corner)=>block(x,y,r.x+r.w/2,r.y+r.h/2,r.w/2,r.h/2,corner);
function surface(x,y){
  const outer=block(x,y,360,140,352,128,9);
  if(outer>0)return [0,0];
  let z=5+clamp(-outer*.82,0,6),m=2;
  const panel=layout.find(p=>sd(x,y,p,5)<0);
  if(panel){
    const edge=sd(x,y,panel,5);
    z+=2+clamp(-edge*1.25,0,5);
    m=1;
    const rail=channels.find(c=>sd(x,y,c,3)<0);
    if(rail){
      const d=sd(x,y,rail,3);
      z+=clamp(-d*.7,0,1.3);
      if(y>59&&y<78&&x>rail.x+2&&x<rail.x+rail.w-2){
        const cap=sd(x,y,{x:rail.x+2,y:59,w:rail.w-4,h:19},2);
        if(cap<0){z+=clamp(-cap*1.2,0,3);m=5;}
      }
    }
    const display=wells.find(c=>sd(x,y,c,3)<0);
    if(display){
      const d=sd(x,y,display,3), depth=display.type==='parameter'?2.4:display.type==='icon'?3.5:7;
      z-=clamp(-d*1.1,0,depth);
      m=display.type==='parameter'?(d<-1.7?9:6):d<-2.7?(display.type==='icon'?9:3):6;
    }
  }
  if(screwAt(x,y)){z+=2.7;m=8;}
  return [z,m];
}

function voiceMark(shape,u,v){
  // Marks live in the central square, irrespective of how wide the screen is.
  const a=u-.5,b=v-.5;
  switch(shape){
    case 'ring': case 'rings': {
      const r=Math.hypot(a,b*1.67), limit=shape==='ring'?.365:.41;
      return r<limit && (Math.abs(r-(limit-.025))<.021||Math.abs(r-.20)<.022||
        (shape==='rings'&&Math.abs(r-.087)<.019));
    }
    case 'rails':
      return Math.abs(a)<.39&&[.27,.42,.57,.72].some(y=>Math.abs(v-y)<.029);
    case 'swell':
      return u>.13&&u<.88&&Math.abs(b)<.27*Math.exp(-((u-.16)**2)*10) &&
        Math.floor(u*18)%3!==1;
    case 'burst':
      return Math.abs(a)<.34&&Math.abs(b)<.41&&
        Math.abs((u+.7*v)% .22-.11)<.043;
    case 'bend': {
      const bend=.17*Math.sin(a*7);
      return Math.abs(a)<.37&&
        (Math.abs(b-bend-.10)<.026||Math.abs(b-bend+.10)<.026||
          (u>.32&&u<.66&&Math.abs(b-bend)<.026));
    }
    case 'nodes':
      return [[.23,.51,.077],[.40,.33,.06],[.55,.62,.10],[.76,.43,.075],[.78,.68,.052]]
        .some(([x,y,r])=>Math.hypot(u-x,(v-y)*.9)<r);
    case 'mesh':
      return Math.abs(a)<.33&&Math.abs(b)<.26&&
        (Math.abs((u+.7*v)%.18-.09)<.025||Math.abs((u-.7*v+1)%.18-.09)<.025);
    case 'ping':
      return (Math.abs(a)<.022&&Math.abs(b)<.34)||(Math.abs(b)<.029&&Math.abs(a)<.34)||
        [ .16,.28,.40 ].some(r=>Math.abs(Math.abs(a)-r)<.019&&Math.abs(Math.abs(b)-r*.66)<.023);
    case 'hatch':
      return Math.abs(a)<.36&&Math.abs(b)<.29&&Math.abs((u+v*.49)%.17-.08)<.028;
    case 'fan':
      return u>.14&&u<.87&&[.18,.34,.50,.66,.82].some(s=>Math.abs(v-(.52+(s-.52)*u*1.35))<.024);
    case 'ripple':
      return Math.abs(a)<.37&&[.27,.49,.70].some(y=>Math.abs(v-y-.10*Math.sin(u*8))<.025);
    case 'spray':
      return Math.abs(a)<.39&&Math.abs(b)<(.41-Math.abs(a)*.5)&&
        (Math.floor(u*15)+Math.floor(v*12)*3)%7===0;
    case 'cross':
      return Math.abs(a)<.37&&[.60,-.60].some(s=>Math.abs(b-a*s)<.026);
    case 'ladder':
      return Math.abs(a)<.32&&v>.23&&v<.77&&
        (Math.abs(Math.abs(a)-.26)<.028||Math.abs(v%.15-.07)<.027);
    case 'steps':
      return u>.14&&u<.87&&Math.abs(v-(.74-Math.floor((u-.14)*7)*.10))<.049;
    default: return false;
  }
}
let demoUntil=0, frameTime=0, colorVoiceFaces=false;
function signalInk(px,py,x,y,k,bg){
  const r=wells.find(a=>sd(px,py,a,3)<-3);
  if(!r)return bg;
  const u=(px-r.x)/r.w,v=(py-r.y)/r.h;
  if(r.type==='parameter')return bg;
  const color=banks[r.bankId].color;
  const pale=[225,225,199], dark=[37,39,32];
  const grid=r.type==='icon'?[188,190,171]:[70,73,58];
  const phase=raster('bayer',x,y);
  if((Math.floor(px)%10===0&&y%2===0)||(Math.floor(py)%8===0&&x%2===0))bg=grid;
  if(r.type==='pipe'){
    if(v>.56&&v<.65&&phase<.4)bg=[157,157,138];
    const marker=Math.abs(((u*4)%1)-.5)<.055;
    return marker&&v>.28&&v<.66?color:bg;
  }
  if(r.type==='icon'){
    const side=Math.min(r.w,r.h)*.92;
    const u1=.5+(px-r.x-r.w/2)/side, v1=.5+(py-r.y-r.h/2)/side;
    if(v>.83&&v<.9&&Math.abs(u-.5)<.12&&phase<.72)return color;
    if(colorVoiceFaces){
      const substrate=color.map(c=>Math.round(c*.93+10-(phase<.18?12:0)));
      return voiceMark(r.channel.shape,u1,v1)?pale:substrate;
    }
    return voiceMark(r.channel.shape,u1,v1)?dark:bg;
  }
  // Fireworks occupy the recessed strip, with a different movement per voice.
  const lane=Math.min(3,Math.floor(u*4)), local=(u*4)%1;
  if(local<.03&&y%5===0)bg=grid;
  const base=sample?.69:Math.max(0,demoUntil-frameTime)/950;
  const controls=params[r.bankId*4+lane];
  const elapsed=1-base;
  const duration=.24+controls.decay*.0076;
  const life=Math.max(0,1-elapsed/duration)*controls.volume/100;
  const pitch=2**(controls.pitch/24);
  if(life<=0||local<.05||local>.96||v<.16||v>.85)return bg;
  const shape=banks[r.bankId].voices[lane][1];
  const time=elapsed;
  const a=local-.5,b=v-.5;
  if(shape.startsWith('ring')||shape==='nodes'){
    const d=Math.hypot(a,b*.7);
    if(Math.abs(d-(time*.40+.09)*pitch)<.026||Math.abs(d-(time*.25+.055))<.019&&phase<.66)return pale;
  }else if(shape==='ping'){
    const d=Math.hypot(a,b*.7);
    if(Math.abs(d-(time*.45+.05))<.055&&phase<.55)return pale;
  }else if(['rails','hatch','burst','mesh','spray','fan'].includes(shape)){
    if(Math.abs(b)<life*(.08+.31*Math.abs(Math.sin(local*16*pitch+time*11)))&&
       (shape==='burst'?phase<.50:Math.floor(local*13)%3!==1))return pale;
  }else{
    const wav=shape==='steps'?.66-Math.floor(local*6)*.06:.5+Math.sin(local*(7+lane)*pitch+time*15)*life*.45;
    if(Math.abs(v-wav)<.028||shape==='cross'&&Math.abs(v-(1-wav))<.028)return pale;
    if(v>wav&&v<.82&&phase<.36*life)return color;
  }
  return bg;
}
const labels=[
  ...layout.flatMap(bank=>[[bank.x+20,41,bank.name,'title',fullRack?8:11,bank.w-36]]),
  ...channels.flatMap((r,i)=>[[r.x+r.w/2,68,r.name,'',fullRack?6.3:8,r.w-6],
                             [r.x+6,139,String(fullRack?i+1:i+5).padStart(2,'0'),'left',6,r.w-10]]),
  ...layout.map(bank=>[bank.x+channelInset+5,249,'FIREWORKS','left',5.5,bank.w-25])
];
function stampLabels() {
  const pane=document.getElementById('legends');
  stampParameters(pane);
  if(fullRack){document.title='dvd.drum · Vier Voice-Bänke';document.querySelector('h1').textContent=document.title;}
  for(const [x,y,text,kind,size,max] of labels){
    const node=document.createElement('span');
    node.className='stamp '+kind;
    node.textContent=text;node.dataset.point=x+','+y;
    node.style.fontSize=size/assembly.width*100+'cqw';
    node.style.maxWidth=max/assembly.width*100+'cqw';
    pane.appendChild(node);
  }
  document.getElementById('demoHit').onclick=()=>{
    if(demoUntil>performance.now())return;
    demoUntil=performance.now()+950;
    const tick=()=>{render();if(demoUntil>performance.now())setTimeout(tick,55);};
    tick();
  };
}
function stampParameters(pane, transform=(x,y)=>[x,y], width=assembly.width, scaleX=1) {
  for(const row of parameterRows){
    const {voice,param}=row;
    const label=document.createElement('label');
    label.className='rack-param';
    label.dataset.bank=voice.bankId;
    const [x,y]=transform(row.x+row.w/2,row.y+row.h/2);
    label.dataset.point=x+','+y;
    label.style.width=row.w*scaleX/width*100+'%';
    label.style.setProperty('--bank', 'rgb('+banks[voice.bankId].color.join(',')+')');
    const caption=document.createElement('span');
    caption.textContent=param.short;
    const input=document.createElement('input');
    input.type='range';input.min=String(param.min);input.max=String(param.max);
    input.value=String(params[voice.index][param.id]);
    input.setAttribute('aria-label', (voice.index+1)+' '+voice.name+' '+param.label);
    const set=()=>{
      params[voice.index][param.id]=Number(input.value);
      input.style.setProperty('--level', (input.value-param.min)/(param.max-param.min)*100+'%');
      input.title=param.label+' '+input.value+(param.id==='pitch'?' st':'%');
      input.setAttribute('aria-valuetext',input.value+(param.id==='pitch'?' semitones':' percent'));
    };
    input.addEventListener('input',set);
    set();
    label.append(caption,input);
    pane.appendChild(label);
  }
}
function seatLabels(cos,sin) {
  frameTime=performance.now();
  const middle=assembly.height/2;
  for(const label of document.querySelectorAll('.stamp,.rack-param')){
    const [x,y]=label.dataset.point.split(',').map(Number),[z]=surface(x,y);
    label.style.left=x/assembly.width*100+'%';
    label.style.top=(middle+(y-middle)*cos-z*sin)/assembly.height*100+'%';
    label.style.setProperty('--tilt',Math.atan2(sin,cos)+'rad');
  }
}

