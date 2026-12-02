// The source studies are imported as geometry, then sampled in this one scene.
const assembly={width:720,height:604};
const lowerY=279, bankY=43, bankX=16, bankScale=.76;
const knobCenter=[lower.knobCenter[0], lower.knobCenter[1]+lowerY];
const topNameplate={x:22,y:22,w:676,h:39};
const bankCarrier={x:24,y:61,w:532,h:242};
const masterPanel={x:562,y:67,w:135,h:231};
const masterModes=['CLN','TAPE','CONS','BIT','SPC','RIOT','PURE','IRON'];
const masterNames=['Clean','Tape','Console','Bit','Space','Riot','Pure','Iron'];
const modeKeys=masterModes.map((text,i)=>({x:573+(i%4)*28.5,y:91+Math.floor(i/4)*17,w:26,h:14,text}));
let masterMode=2, withScrews=false;
const screenLabels=[];
const framebuffer=document.createElement('canvas');
const frameContext=framebuffer.getContext('2d');
const paintChoice=new URLSearchParams(location.search).get('palette')||'earth';
const bankPalettes={
  original:[[170,85,0],[170,0,170],[0,139,145],[0,128,26]],
  earth:[[170,87,27],[110,54,102],[15,111,118],[80,118,48]],
  warm:[[166,50,31],[177,83,27],[178,122,32],[160,145,72]]
};
let finishesByBank=bankPalettes[paintChoice]||bankPalettes.earth;
bank.recolor(finishesByBank);
const masterWells=[
  {x:573,y:132,w:113,h:30,type:'master-wave'},
  {x:573,y:171,w:113,h:56,type:'master-values'},
  {x:573,y:235,w:113,h:45,type:'master-meter'}
];
const bottomPanel={x:23,y:541,w:674,h:38};
const bottomKeys=Array.from({length:16},(_,i)=>({x:31+i*41.4,y:548,w:37,h:22,on:i===0}));
const shellBolts=[[18,23],[702,23],[18,572],[702,572]];
const sd=(x,y,r,corner)=>block(x,y,r.x+r.w/2,r.y+r.h/2,r.w/2,r.h/2,corner);
function screwAt(x,y){return withScrews?fullSampleScrew(x,y,shellBolts):null;}
function surface(x,y){
  const outer=block(x,y,360,301,352,290,9);
  if(outer>0)return [0,0];
  const base=5+clamp(-outer*.82,0,6);
  if(y>63&&y<299&&x<553){
    const child=bank.surface((x-bankX)/bankScale,y-bankY);
    if(child[1]!==0&&!(child[1]===2&&child[0]<=11)){
      const bankU=(x-bankX)/bankScale;
      const bay=Math.floor((bankU-22)/171);
      if(child[1]===1&&bay>=0&&bay<4&&y>=77&&y<=91&&((bankU-22)%171)<151&&((bankU-22)%171)>12)
        return [child[0]+1.2,14+bay];
      return [child[0]+(bay%2===0?2:0),child[1]===1?(bay===0||bay===3?10:1):child[1]];
    }
  }
  if(y>300&&y<534){
    const child=lower.surface(x,y-lowerY);
    if(child[1]!==0&&!(child[1]===2&&child[0]<=11)){
      const isMorph=x>434&&y<407;
      const material=child[1]!==1?child[1]:x<430?18:isMorph?11:10;
      return [child[0]+(x<430?2.5:isMorph?1.5:0),material];
    }
  }
  if(screwAt(x,y))return [base+3,8];
  for(const panel of [topNameplate,masterPanel,bottomPanel]){
    const edge=sd(x,y,panel,6);
    if(edge>=0)continue;
    const z=base+2+clamp(-edge*1.25,0,5)+(panel===topNameplate?1:panel===masterPanel?3:0);
    for(const well of masterWells){
      const inside=sd(x,y,well,3);
      if(inside<0)return [z-clamp(-inside*1.35,0,well.type==='master-values'?3.5:8),inside<-3?(well.type==='master-values'?9:3):6];
    }
    for(const key of bottomKeys){
      const inside=sd(x,y,key,2);
      if(inside<0)return [z+clamp(-inside*1.1,0,4),key.on?4:5];
    }
    if(panel===masterPanel){
      for(const [i,key] of modeKeys.entries()){
        const inside=sd(x,y,key,2);
        if(inside<0)return [z+clamp(-inside*1.3,0,3.8),i===masterMode?4:5];
      }
    }
    return [z,panel===masterPanel?12:panel===topNameplate?11:10];
  }
  const carrier=sd(x,y,bankCarrier,7);
  if(carrier<0)return [base+clamp(-carrier*1.2,0,2.4),13];
  if(y>301&&y<535&&x>428&&x<434)return [base-2,13];
  return [base,2];
}
function signalInk(px,py,x,y,k,bg){
  if(py>=65&&py<295&&px<554)return bank.signalInk((px-bankX)/bankScale,py-bankY,x,y,k,bg);
  if(py>=300&&py<534)return lower.signalInk(px,py-lowerY,x,y,k,bg);
  const well=masterWells.find(r=>sd(px,py,r,3)<-3);
  if(!well)return bg;
  const u=(px-well.x)/well.w,v=(py-well.y)/well.h;
  if((x%9===0&&y%2===0)||(y%7===0&&x%2===0))bg=well.type==='master-values'?[185,190,174]:[65,69,55];
  if(well.type==='master-wave'){
    const tone=Math.sin(u*(35+masterMode*5));
    const wave=.62+.19*(masterMode===3?Math.round(tone*2)/2:masterMode===5?Math.max(-.57,Math.min(.57,tone*1.8)):tone);
    if(u>.07&&Math.abs(v-wave)<.062)return [221,223,199];
  }
  if(well.type==='master-meter'){
    const lane=Math.floor(u*12), column=(u*12)%1;
    const energy=bank.demoStrength();
    if(column>.2&&column<.7&&v>.83-energy*(.26+.40*Math.sin(lane*1.7)**2)&&v<.87)
      return lane>8?[207,49,32]:[212,217,184];
  }
  return bg;
}

const labels=[
  [170,43,'16 VOICE PERCUSSION','left',7,156],[668,51,'INSTRUMENTS','right',5,74],
  [573,83,'MASTER','title',8,95],
  [580,141,'POLISH','left lit',5.5,35],
  ...['CUT','RES','DRIVE','GLUE','AIR','WIDTH','VOL','OSC','OS'].map((t,i)=>[579+(i%3)*35,185+Math.floor(i/3)*14,t,'left',5.8,31]),
  ...bottomKeys.map((r,i)=>[r.x+r.w/2,559,String(i+1).padStart(2,'0'),r.on?'lit':'',6,24]),
  [25,590,'|','left lit caret',10,20],
  ...bank.labels.map(([x,y,text,kind,size,max])=>[bankX+x*bankScale,y+bankY,text,kind==='title'?'left lit':kind,size*.83,max*bankScale]),
  [179,lowerY+43,'A–D  ·  SHAPE','left lit',5.9,100],
  [299,lowerY+43,'E–H  ·  TIMBRE','left lit',5.9,113],
  ...lower.labels.map(([x,y,text,kind,size,max])=>[x,y+lowerY,text,x<430&&kind==='title'?'title lit':kind,size??(kind.includes('title')?9:6.4),max])
];
function stampLabels(){
  const pane=document.getElementById('legends');
  for(const [x,y,text,kind,size,max] of labels){
    if([3,9].includes(surface(x,y)[1])){
      screenLabels.push({x,y,text,kind,size,max});
      continue;
    }
    const node=document.createElement('span');
    node.className='stamp '+kind;
    node.textContent=text;node.dataset.point=x+','+y;
    node.style.fontSize=size/assembly.width*100+'cqw';
    if(max)node.style.maxWidth=max/assembly.width*100+'cqw';
    pane.appendChild(node);
  }
  importRackLogos(pane);
  for(const [i,key] of modeKeys.entries()){
    const btn=document.createElement('button');
    btn.className='stamp mode-key';
    btn.dataset.point=(key.x+key.w/2)+','+(key.y+key.h/2);
    btn.textContent=key.text;
    btn.setAttribute('aria-label',masterNames[i]);
    btn.setAttribute('aria-pressed',String(i===masterMode));
    btn.style.width=key.w/assembly.width*100+'%';
    btn.style.height=key.h/assembly.height*100+'%';
    btn.onclick=()=>{
      masterMode=i;
      for(const [n,b] of [...pane.querySelectorAll('.mode-key')].entries())b.setAttribute('aria-pressed',String(n===i));
      render();
    };
    pane.appendChild(btn);
  }
  const palettePicker=document.getElementById('bankPalette');
  palettePicker.value=Object.hasOwn(bankPalettes,paintChoice)?paintChoice:'earth';
  palettePicker.onchange=()=>{
    finishesByBank=bankPalettes[palettePicker.value];
    bank.recolor(finishesByBank);
    for(const input of document.querySelectorAll('.rack-param'))
      input.style.setProperty('--bank','rgb('+finishesByBank[Number(input.dataset.bank)].join(',')+')');
    render();
  };
  document.getElementById('voiceFaceColor').onchange=e=>{bank.setVoiceFaces(e.target.checked);render();};
  document.getElementById('hardwareScrews').onchange=e=>{withScrews=e.target.checked;render();};
  if(document.fonts?.load)document.fonts.load('700 16px PlateInter').then(()=>render());
  bank.stampParameters(pane,(x,y)=>[bankX+x*bankScale, y+bankY],assembly.width,bankScale);
  document.getElementById('demoHit').onclick=()=>bank.pulse(render);
}
function seatLabels(cos,sin){
  bank.beginFrame();
  const middle=assembly.height/2;
  for(const label of document.querySelectorAll('.stamp,.rack-param')){
    const [x,y]=label.dataset.point.split(',').map(Number),[z]=surface(x,y);
    label.style.left=x/assembly.width*100+'%';
    label.style.top=(middle+(y-middle)*cos-z*sin)/assembly.height*100+'%';
    label.style.setProperty('--tilt',Math.atan2(sin,cos)+'rad');
  }
}

// A single rendered frame: native pixel art below, high-resolution ink
// clipped to the floor of its physical display before the image is presented.
function presentFrame(image,w,h,cos,sin){
  framebuffer.width=w;framebuffer.height=h;
  frameContext.putImageData(image,0,0);
  const out=2, k=w/assembly.width, mid=assembly.height/2;
  cv.width=w*out;cv.height=h*out;
  ctx.imageSmoothingEnabled=false;
  ctx.drawImage(framebuffer,0,0,cv.width,cv.height);
  ctx.save();
  ctx.scale(out*k,out*k);
  for(const label of screenLabels){
    const {x,y,text,kind,size,max}=label;
    const [z,m]=surface(x,y);
    const well=(y>300?lower.wells.map(r=>({...r,y:r.y+lowerY})):
      x>555?masterWells:bank.wells.map(r=>({...r,x:bankX+r.x*bankScale,y:r.y+bankY,w:r.w*bankScale})))
      .find(r=>sd(x,y,r,3)<0);
    if(!well)continue;
    ctx.save();
    const top=mid+(well.y+3-mid)*cos-z*sin;
    ctx.beginPath();ctx.rect(well.x+3,top,well.w-6,(well.h-6)*cos);ctx.clip();
    ctx.translate(x,mid+(y-mid)*cos-z*sin);
    ctx.scale(1,cos);
    ctx.font='700 '+Math.max(size,6.7)+'px PlateInter, sans-serif';
    ctx.fillStyle=m===3||well.type==='icon'&&bank.hasColorVoiceFaces()?'#fbf8e9':'#171a13';
    ctx.textBaseline='middle';
    ctx.textAlign=kind.includes('left')?'left':kind.includes('right')?'right':'center';
    ctx.fillText(text,0,0,max??90);
    ctx.restore();
  }
  ctx.restore();
}
// Short registration marks are printed after shading, but only on the metal face.
function surfacePrint(x,y){
  const local=y-lowerY, trace=[187,174,128], fine=[139,132,103];
  if(x>23&&x<427&&local>23&&local<253){
    // Silkscreen along the exposed bridge and local panel breaks.
    if(x>177&&x<412&&Math.abs(local-147.1)<.7)return trace;
    if(x>178&&x<412&&Math.abs(local-149.5)<.44&&Math.floor(x)%8<5)return fine;
    if(x>169&&x<173&&local>59&&local<233&&(Math.abs(x-170.7)<.52||Math.floor(local)%14<2))return fine;
    for(const lane of [177,236,295,354]){
      if(Math.abs(x-lane)<.55&&Math.abs(local-147)<3.45)return trace;
      if(Math.abs(x-(lane+2))<.85&&Math.abs(local-147)<1.1)return [221,206,155];
    }
    if(x>178&&x<412&&Math.abs(local-49)<.55&&(x<283||x>297))return fine;
  }
  if(x>543&&x<584&&y>35&&y<48&&((x+y*.52)%7)<.68)return [94,96,81];
  return null;
}

function colorBand(m,rgb) {
  const tone=finishesByBank[m-14];
  return tone.map((v,i)=>Math.round(v*.84+rgb[i]*.16));
}

function importRackLogos(pane){
  for(const [id,x,y,w,position] of [['deckLogo',99,43,120,''],['badgeLogo',648,40,43,'']]){
    const template=document.getElementById(id);
    const stamp=document.createElement('span');
    stamp.className='stamp rack-logo '+position;
    stamp.dataset.point=x+','+y;
    stamp.style.width=w/assembly.width*100+'%';
    stamp.appendChild(template.content.cloneNode(true));
    pane.appendChild(stamp);
  }
}
