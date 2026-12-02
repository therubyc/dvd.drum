"""Build the lower rack study with the reference probe's pixel renderer."""
from base64 import b64encode
from pathlib import Path
import re
import sys

HERE=Path(__file__).resolve().parent
PLUGIN_UI=HERE.parents[1]/'plugin'/'ui'
probe=(HERE/'pixel-relief.html').read_text(encoding='utf-8-sig')
full='--full' in sys.argv
all_banks='--all-banks' in sys.argv or full
bank=all_banks or '--bank' in sys.argv
scene=(HERE/('bank-relief-scene.js' if bank else 'lower-relief-scene.js')).read_text(encoding='utf-8-sig')
start=probe.index('  const kr=Math.hypot')
end=probe.index('  if(screwAt',start)
knob=probe[start:end].replace('    if(material===6) z+=.55*Math.cos(Math.atan2(y-81,x-294)*42);',
                            '    if(material===6) z+=.55*Math.cos(Math.atan2(y-81,x-294)*42);\n    return [z,material];')
scene='function referenceKnob(x,y,z,material){\n'+knob+'  return null;\n}\n'+scene
if full:
    bank_source=(HERE/'bank-relief-scene.js').read_text(encoding='utf-8-sig').replace("const fullRack=query.has('rack');",'const fullRack=true;')
    lower_source=(HERE/'lower-relief-scene.js').read_text(encoding='utf-8-sig')
    sampler=probe[probe.index('function screwAt'):probe.index('function surface')]
    sampler=sampler.replace('function screwAt(x,y)', 'function fullSampleScrew(x,y,points)').replace('of bolts','of points')
    bank_exports="""return {surface,signalInk,labels,bolts,wells,stampParameters,
      recolor(colors){for(const [i,palette] of colors.entries())banks[i].color=palette;},
      setVoiceFaces(on){colorVoiceFaces=on;},hasColorVoiceFaces(){return colorVoiceFaces;},
      beginFrame(){frameTime=performance.now();},
      demoStrength(){return sample?.69:Math.max(0,demoUntil-frameTime)/950;},
      pulse(render){
        if(demoUntil>performance.now())return;
        demoUntil=performance.now()+950;
        const tick=()=>{render();if(demoUntil>performance.now())setTimeout(tick,55);};
        tick();
      }
    };"""
    scene=(scene[:scene.index('const assembly=')]+sampler
        +'\nconst bank=(()=>{function screwAt(x,y){return null;}\n'
        +bank_source+'\n'+bank_exports+'})();\n'
        +'const lower=(()=>{function screwAt(x,y){return null;}\n'
        +lower_source+'\nreturn {surface,signalInk,labels,bolts,knobCenter,wells};})();\n'
        +(HERE/'full-study-scene.js').read_text(encoding='utf-8-sig'))
s=probe.replace('dvd.drum · 2,5D-Renderprobe','dvd.drum · Gesamtstudie' if full else 'dvd.drum · Voice-Bank' if bank else 'dvd.drum · Edit / Morph / Twist')
s=s.replace('Maschinengraues Panel mit eingelassenem Display, vier erhöhten Tasten, Schrauben und Drehknopf',
            'Zusammenhängendes Relief aus Edit, Morph und Twist mit einem Knob aus der Originalprobe')
s=s.replace('value="240">240 × 120','value="720">720 × 280').replace('value="360">360 × 180','value="900">900 × 350').replace('value="540" selected>540 × 270','value="1080" selected>1080 × 420')
font=b64encode((PLUGIN_UI/'fonts'/'inter-700.woff2').read_bytes()).decode('ascii')
s=s.replace('</style>',f'''@font-face{{font-family:PlateInter;src:url(data:font/woff2;base64,{font}) format("woff2");font-weight:700}}
main{{width:min(100% - 32px,1420px)}}.stage{{container-type:inline-size}}
#legends{{position:absolute;inset:0;pointer-events:none;line-height:1;color:#262920}}
.stamp{{position:absolute;transform:translate(-50%,-50%) rotateX(var(--tilt,0rad));white-space:nowrap;overflow:hidden;font:700 1cqw/1 PlateInter,sans-serif;letter-spacing:.045em}}
.stamp.left,.stamp.title{{transform:translate(0,-50%) rotateX(var(--tilt,0rad))}}
.stamp.right{{transform:translate(-100%,-50%) rotateX(var(--tilt,0rad))}}.stamp.title{{font-size:1.55cqw;letter-spacing:.10em}}
.stamp.lit{{color:#f5efdc}}.stamp.value{{font-size:2.55cqw}}
</style>''')
s=s.replace('</style>', """
.rack-param{position:absolute;transform:translate(-50%,-50%) rotateX(var(--tilt,0rad));
box-sizing:border-box;padding:0 .22cqw;pointer-events:auto;
display:grid;grid-template-columns:37% 1fr;gap:.22cqw;align-items:center;
font:700 clamp(5px,.65cqw,10px)/1 PlateInter,sans-serif;letter-spacing:.015em}
.rack-param input{appearance:none;display:block;width:100%;margin:0;height:12px;background:none;
border:0;cursor:ew-resize}
.rack-param input::-webkit-slider-runnable-track{height:3px;background:linear-gradient(to right,var(--bank) 0 var(--level),#777b68 var(--level) 100%);box-shadow:0 1px #e7e8d8}
.rack-param input::-webkit-slider-thumb{appearance:none;width:4px;height:7px;margin-top:-2px;border:0;background:#242720;box-shadow:1px 0 #e7e8d7}
.rack-param input::-moz-range-track{height:3px;background:#777b68}
.rack-param input::-moz-range-progress{height:3px;background:var(--bank)}
.rack-param input::-moz-range-thumb{width:3px;height:7px;border:0;border-radius:0;background:#242720}
.rack-param input:focus-visible{outline:2px solid #3b49b2;outline-offset:1px}
</style>""")
s=s.replace('</canvas>', '</canvas><div id="legends" aria-hidden="true"></div>')
s=s.replace('const pads = Array.from({length:4},(_,i) => 63+i*45);','')
s=s.replace('const bolts = [[28,28],[333,28],[28,153],[333,153]];','')
a=s.index('function surface(');b=s.index('function render()',a)
s=s[:a]+scene+'\n'+s[b:]
s=s.replace('h=w/2,k=360/w','h=Math.round(w*assembly.height/assembly.width),k=assembly.width/w')
s=s.replace('  cv.width=w;','  seatLabels(cos,sin);\n  cv.width=w;')
s=s.replace('((y+.5)*k-90)/cos+90','((y+.5)*k-assembly.height/2)/cos+assembly.height/2')
s=s.replace('const albedo=[0,182,151,38,135,200,67,156,160];','const albedo=[0,182,151,38,135,200,67,156,160,197];')
s=s.replace("'cluster','bayer','cross','stipple','bayer'];","'cluster','bayer','cross','stipple','bayer','bayer'];")
a=s.index('      }else if(m===7)');b=s.index('\n    }\n    data[j]',a)
s=s[:a]+'''      }else if(m===3||m===9){
        rgb=signalInk(px,py,x,worldY,k,rgb);
      }else if(m===1){
        const radius=Math.hypot(px-knobCenter[0],py-knobCenter[1]);
        const angle=Math.atan2(py-knobCenter[1],px-knobCenter[0]);
        if(radius>31.5&&radius<35&&angle>-.96*Math.PI&&angle<.19*Math.PI&&Math.abs(Math.sin(angle*12))<.21)
          rgb=[85,86,76];
      }'''+s[b:]
s=s.replace('\nrender();\n</script>','\nstampLabels();\nrender();\n</script>')
if full:
    s=s.replace('720 × 280','720 × 604').replace('900 × 350','900 × 755').replace('1080 × 420','1080 × 906')
    s=s.replace('Erhöhte Viererbank mit eingelassenem Patch-Kanal, vier Voice-Displays und Hit-Anzeigen','Gesamtes Rack mit Voice-Bänken, Master, Morph und Edit')
if all_banks:
    s=s.replace("const fullRack=query.has('rack');", 'const fullRack=true;')
if bank:
    s=s.replace('<div class="controls">','<div class="controls"><button id="demoHit">Impulse zeigen</button>')
    s=s.replace('</style>', 'button{background:#242858;border:1px solid #9396be;color:white;padding:6px 9px;font:inherit;cursor:pointer}</style>')
    s=s.replace('Zusammenhängendes Relief aus Edit, Morph und Twist mit einem Knob aus der Originalprobe','Erhöhte Viererbank mit eingelassenem Patch-Kanal, vier Voice-Displays und Hit-Anzeigen')
if full:
    s=s.replace('Erhöhte Viererbank mit eingelassenem Patch-Kanal, vier Voice-Displays und Hit-Anzeigen','Gesamtes Rack mit Voice-Bänken, Master, Morph und Edit')
    s=s.replace('<button id="demoHit">Impulse zeigen</button>','<button id="demoHit">Impulse zeigen</button><label><input id="hardwareScrews" type="checkbox">Schrauben</label><label><input id="voiceFaceColor" type="checkbox">Farbige Voice-Felder</label><label>Bankfarben <select id="bankPalette"><option value="earth">Gedämpft</option><option value="original">Original</option><option value="warm">808-inspiriert</option></select></label>')
    s=s.replace('  ctx.putImageData(image,0,0);','  presentFrame(image,w,h,cos,sin);')
    s=s.replace('    data[j]=rgb[0];', '    if(m===1||m===11||m===12||m===18)rgb=surfacePrint(px,py)||rgb;\n    data[j]=rgb[0];')
    s=s.replace('      if(m===8){','      if(m>=14&&m<=17){rgb=colorBand(m,rgb);\n      }else if(m===8){')
    s=s.replace('160,197];','160,197,173,198,154,114,151,151,151,151,86];')
    s=s.replace("'stipple','bayer','bayer'];","'stipple','bayer','bayer','bayer','bayer','bayer','bayer','bayer','bayer','bayer','bayer'];")
    s=s.replace('<div id="legends" aria-hidden="true">','<div id="legends">')
    source=(PLUGIN_UI/'index.html').read_text(encoding='utf-8-sig')
    definitions=re.search(r'<defs>.*?</defs>',source,re.S).group(0)
    heading=re.search(r'<svg width="262".*?</svg>',source,re.S).group(0)
    badge=re.search(r'<svg width="72".*?</svg>',source,re.S).group(0)
    s=s.replace('</main>',f'<svg width="0" height="0" style="position:absolute" aria-hidden="true">{definitions}</svg>'
        f'<template id="deckLogo">{heading}</template><template id="badgeLogo">{badge}</template></main>')
    s=s.replace('</style>', """
.rack-logo svg{width:100%;height:auto;display:block;filter:none}
.stamp.mode-key{pointer-events:auto;background:transparent;color:#2a2a20;border:0;padding:0;
font:700 .83cqw/1 PlateInter,sans-serif;cursor:pointer}
.stamp.mode-key[aria-pressed=true]{color:#fff4db}
.stamp.mode-key:focus-visible{outline:2px solid #5765f2}
.caret{animation:wait 1.1s steps(1,end) infinite} @keyframes wait{50%{opacity:0}}
@media(prefers-reduced-motion:reduce){.caret{animation:none}}
</style>""")
(HERE/('dvd-drum-gesamtstudie.html' if full else 'vier-baenke-fireworks.html' if all_banks else 'bank-formteil.html' if bank else 'untere-modulgruppe.html')).write_text(s,encoding='utf-8')
