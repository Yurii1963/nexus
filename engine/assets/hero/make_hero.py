import json, sys
from PIL import Image
W=H=32
O=(28,22,38,255)          # контур
SKIN=(246,205,165,255); SKIN_S=(222,165,125,255)
HAIR=(120,62,38,255); HAIR_L=(160,92,56,255)
TUN=(64,120,220,255); TUN_S=(42,84,170,255); TUN_L=(110,165,250,255)
BELT=(250,200,60,255)
PANT=(70,60,110,255)
BOOT=(110,66,40,255)
SCARF=(220,60,70,255); SCARF_S=(165,40,55,255)
EYE=(30,26,40,255)

def px(im,x,y,c):
    if 0<=x<W and 0<=y<H: im.putpixel((x,y),c)
def rect(im,x0,y0,x1,y1,c):
    for y in range(y0,y1+1):
        for x in range(x0,x1+1): px(im,x,y,c)

def frame(bob=0, legs=(0,0), lift=(0,0), arm=0, scarf=0, blink=False, sword=0, armup=0):
    im=Image.new('RGBA',(W,H),(0,0,0,0))
    cx=16
    by=bob            # смещение корпуса по Y
    # ноги: (смещение по X, подъём)
    for i,(dx) in enumerate(legs):
        lx=cx-5+i*5+dx; top=22+by; bot=29-lift[i]
        rect(im,lx-1,top-1,lx+3,bot+1,O)
        rect(im,lx,top,lx+2,bot-3,PANT)
        rect(im,lx,bot-3,lx+2,bot,BOOT)
    # корпус
    rect(im,cx-6,13+by,cx+5,23+by,O)
    rect(im,cx-5,14+by,cx+4,22+by,TUN)
    rect(im,cx-5,19+by,cx+4,19+by,BELT)
    rect(im,cx-5,21+by,cx+4,22+by,TUN_S)
    rect(im,cx-4,15+by,cx-2,16+by,TUN_L)
    # шарф
    rect(im,cx-5,12+by,cx+4,14+by,O); rect(im,cx-4,13+by,cx+3,13+by,SCARF)
    sx=cx-6-abs(scarf)
    rect(im,sx,13+by,cx-5,15+by+(1 if scarf else 0),O); rect(im,sx+1,14+by,cx-5,14+by,SCARF); 
    px(im,sx+1,15+by,SCARF_S)
    # голова
    rect(im,cx-6,3+by,cx+5,13+by,O)
    rect(im,cx-5,4+by,cx+4,12+by,SKIN)
    rect(im,cx-5,11+by,cx+4,12+by,SKIN_S)
    rect(im,cx-5,4+by,cx+4,6+by,HAIR); rect(im,cx-5,7+by,cx-4,9+by,HAIR); rect(im,cx-3,4+by,cx,4+by,HAIR_L)
    # глаза
    if blink:
        rect(im,cx+0,9+by,cx+1,9+by,EYE); rect(im,cx+3,9+by,cx+4,9+by,EYE)
    else:
        rect(im,cx+0,8+by,cx+1,9+by,EYE); rect(im,cx+3,8+by,cx+4,9+by,EYE)
    px(im,cx+2,11+by,SKIN_S)
    # рука (ближняя), маятник
    ax=cx+4+arm+(2 if armup else 0); 
    if armup:   # рука вверх (прыжок)
        rect(im,ax-1,8+by,ax+2,15+by,O); rect(im,ax,9+by,ax+1,14+by,TUN_S); rect(im,ax,8+by,ax+1,9+by,SKIN)
    else:
        rect(im,ax-1,14+by,ax+2,20+by,O); rect(im,ax,15+by,ax+1,19+by,TUN_S); rect(im,ax,19+by,ax+1,20+by,SKIN)
    BL=(225,232,245,255); BD=(150,160,185,255)
    hx,hy=ax+1,18+by
    if sword==1:      # замах: меч вверх за плечом
        rect(im,hx+1,2+by,hx+3,hy,O); rect(im,hx+2,3+by,hx+2,hy-2,BL); rect(im,hx,hy-1,hx+4,hy-1,BELT)
    elif sword==2:    # удар: меч вперёд + дуга
        rect(im,hx,hy-2,hx+10,hy+1,O); rect(im,hx+1,hy-1,hx+9,hy,BL); rect(im,hx+1,hy,hx+9,hy,BD); rect(im,hx-1,hy-3,hx,hy+2,BELT)
        for k,(ex,ey) in enumerate([(hx+8,hy-8),(hx+11,hy-5),(hx+12,hy-1),(hx+11,hy+4),(hx+8,hy+7)]): px(im,ex,ey,(255,255,255,255)); px(im,ex-1,ey,(200,220,255,200))
    elif sword==3:    # завершение: меч вниз-вперёд
        for k in range(8): rect(im,hx+k,hy+k//2-1,hx+k+1,hy+k//2+1,O)
        for k in range(8): px(im,hx+k,hy+k//2,BL)
        rect(im,hx-1,hy-2,hx,hy+2,BELT)
    return im

frames=[]
# idle: дыхание + моргание
frames+= [frame(0,(0,0)), frame(0,(0,0)), frame(1,(0,0),arm=0), frame(0,(0,0),blink=True)]
durs=[320,320,320,120]
# run: 6 кадров цикла
run=[ dict(bob=1,legs=(-2,3),lift=(0,1),arm=-2,scarf=2),
      dict(bob=0,legs=(0,2),lift=(0,3),arm=-1,scarf=3),
      dict(bob=1,legs=(2,0),lift=(1,0),arm=0,scarf=2),
      dict(bob=1,legs=(3,-2),lift=(1,0),arm=2,scarf=2),
      dict(bob=0,legs=(2,0),lift=(3,0),arm=1,scarf=3),
      dict(bob=1,legs=(0,-2),lift=(0,1),arm=0,scarf=2)]
for r in run: frames.append(frame(**r))
durs+=[90]*6

frames.append(frame(bob=-1,legs=(-1,2),lift=(3,4),arm=-1,scarf=4,armup=1))   # 10: прыжок вверх
frames.append(frame(bob=0,legs=(-3,3),lift=(1,1),arm=-3,scarf=5,armup=1))     # 11: падение
durs+=[100,100]
frames.append(frame(bob=0,legs=(-1,1),arm=-1,scarf=1,sword=1))                # 12: замах
frames.append(frame(bob=1,legs=(-2,3),arm=3,scarf=3,sword=2))                 # 13: удар
frames.append(frame(bob=1,legs=(-2,3),arm=3,scarf=2,sword=3))                 # 14: завершение
durs+=[70,90,120]
sheet=Image.new('RGBA',(W*len(frames),H),(0,0,0,0))
for i,f in enumerate(frames): sheet.paste(f,(i*W,0))
sheet.save('hero_sheet.png')
meta={"generator":"NEXUS Studio demo hero (original)","image":"hero_sheet.png","sheetWidth":W*len(frames),"sheetHeight":H,
 "cellWidth":W,"cellHeight":H,"fps":12,"scale":1,"pixelsPerUnit":32,"pivot":{"x":16,"y":29},"pivotNormalized":{"x":0.5,"y":0.09375},
 "frames":[{"index":i,"x":i*W,"y":0,"w":W,"h":H,"durationMs":durs[i],"clip":["idle"]*4+["run"]*6+["jump","fall","attack","attack","attack"] and (["idle"]*4+["run"]*6+["jump","fall","attack","attack","attack"])[i]} for i in range(len(frames))],
 "clips":[{"name":"idle","from":0,"to":3,"loop":True,"durationMs":sum(durs[:4])},{"name":"run","from":4,"to":9,"loop":True,"durationMs":sum(durs[4:10])},
 {"name":"jump","from":10,"to":10,"loop":False,"durationMs":durs[10]},{"name":"fall","from":11,"to":11,"loop":False,"durationMs":durs[11]},
 {"name":"attack","from":12,"to":14,"loop":False,"durationMs":sum(durs[12:15])}]}
json.dump(meta,open('hero_sheet.json','w'),ensure_ascii=False,indent=1)
# превью
prev=Image.new('RGBA',(W*len(frames)*3,H*3),(52,56,72,255))
big=sheet.resize((sheet.width*3,sheet.height*3),Image.NEAREST); prev.alpha_composite(big); prev.save('preview.png')
