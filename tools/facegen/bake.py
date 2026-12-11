import numpy as np, tri, render, struct
A="/workspace/hw0520/elsa/render/y/meshes/actors/character/character assets"
SL=[('NoseShort','NoseLong'),('NoseDown','NoseUp'),('JawDown','JawUp'),('JawNarrow','JawWide'),('JawBack','JawForward'),('CheeksDown','CheeksUp'),
    ('CheeksIn','CheeksOut'),('EyesMoveDown','EyesMoveUp'),('EyesMoveOut','EyesMoveIn'),('BrowDown','BrowUp'),('BrowOut','BrowIn'),('BrowBack','BrowForward'),
    ('LipMoveDown','LipMoveUp'),('LipMoveIn','LipMoveOut'),('ChinThin','ChinWide'),('ChinMoveUp','ChinMoveDown'),('Overbite','Underbite'),('EyesBack','EyesForward')]
def weights(nam9,nama,race='NordRace'):
    w={}
    for i,(neg,pos) in enumerate(SL):
        x=float(nam9[i])
        if x>0: w[pos]=w.get(pos,0)+x
        elif x<0: w[neg]=w.get(neg,0)-x
    if nama[0]!=0xFFFFFFFF: w['NoseType%d'%nama[0]]=1.0
    if nama[2]!=0xFFFFFFFF: w['EyesType%d'%nama[2]]=1.0
    if nama[3]!=0xFFFFFFFF: w['LipType%d'%nama[3]]=1.0
    w['R_'+race]=1.0
    return w
def apply(base,cm,rm,w):
    v=base.copy()
    for k,x in w.items():
        if k.startswith('R_'):
            if k[2:] in rm: v+=rm[k[2:]]*x
        elif k in cm: v+=cm[k]*x
    return v
