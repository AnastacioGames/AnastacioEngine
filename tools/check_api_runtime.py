"""Confere no runtime os atributos de KX_Camera, KX_Scene e KX_GameObject documentados em docs (limites, erros, tipos).

Uso: AnastacioRuntime --server -p tools/check_api_runtime.py cena.range - saida.txt   (cena com camera; ver docs/auditoria-api-docs.md)
Cada linha CAM com "OK" confirma que o valor fora da faixa foi limitado como a referencia diz; "DIVERGE" e problema.
Escrito para o runtime Linux 0.7.3; objetos sem fisica levantam AttributeError nas velocidades (esperado).
"""
import bge, sys, math
from bge import logic
OUT=sys.argv[-1]
L=[]
def log(*a): L.append(" ".join(str(x) for x in a))
sc=logic.getCurrentScene()
cam=sc.active_camera
log("camera:",cam, "objs:",[o.name for o in sc.objects])
# KX_Camera: round trip e limites documentados (nome, valor dentro, valor fora, esperado apos fora)
T=[("focusMode",2,9,3),("trackMode",1,9,2),("dofQuality",2,9,2),("dofBlur",8.0,99.0,32.0),("speedBlurStrength",1.0,9.0,2.0),
("speedBlurMaxSpeed",50.0,0.0,0.1),("directionalBlurMax",0.1,9.0,0.2),("catEyeStrength",0.7,9.0,1.0),("chromaticStrength",2.0,99.0,5.0),
("vignetteStrength",0.5,9.0,1.0),("vignetteRadius",1.0,9.0,2.0),("fisheyeStrength",0.5,-9.0,-1.0),("shakeAmplitude",0.1,9.0,0.5),
("shakeFrequency",30.0,999.0,60.0),("shakeDecay",3.0,99.0,20.0),("trackSpeed",1.0,99.0,10.0),("trackLimit",1.0,99.0,3.1416),
("trackDeadzone",0.2,9.0,0.5),("droneAmplitude",2.0,99.0,20.0),("trackBank",1.0,99.0,5.0),("focusSmooth",1.0,99.0,10.0),("focusRange",3.0,-1.0,0.0)]
for n,ok,bad,exp in T:
    try:
        setattr(cam,n,ok); a=getattr(cam,n)
        try: setattr(cam,n,bad); b=getattr(cam,n); r="clamp->%s"%b
        except Exception as e: b=None; r="erro %s"%type(e).__name__
        log("CAM",n,"set",ok,"->",a,"|","fora",bad,r,"| doc diz",exp, "OK" if (b is not None and abs(b-exp)<1e-3) else "DIVERGE")
    except Exception as e: log("CAM",n,"FALHOU",type(e).__name__,e)
for n in ("useDof","useSpeedBlur","useDirectionalBlur","useBlurProtect","useCatEye","useChromatic","useChromaticSpeed","useVignette","useShakeRoll","useTrackUpLock"):
    try: setattr(cam,n,True); v1=getattr(cam,n); setattr(cam,n,False); log("CAM",n,v1,getattr(cam,n))
    except Exception as e: log("CAM",n,"FALHOU",e)
for n in ("focusTarget","focusPosition","focusDistance","focusScreenPosition","focusValid","cameraSpeed","shakeTrauma","trackOrientation","gazeDirection","focusObject","focusProperty","focusManualDistance","speedOverride","trackScreenOffset"):
    try: log("CAM RO/geral",n,type(getattr(cam,n)).__name__,getattr(cam,n))
    except Exception as e: log("CAM",n,"FALHOU",type(e).__name__,e)
try: cam.shake(0.5,1.0); log("shake ok trauma",cam.shakeTrauma)
except Exception as e: log("shake FALHOU",e)
try: cam.shakeTrauma=1; log("shakeTrauma gravavel?!")
except Exception as e: log("shakeTrauma RO ok:",type(e).__name__)
# KX_Scene
for n in ("unconvertedObjects","speakers","takes","worldSun","visible","thread_logic_1"):
    try: log("SCN",n,type(getattr(sc,n)).__name__,getattr(sc,n))
    except Exception as e: log("SCN",n,"FALHOU",type(e).__name__,e)
try: log("SCN preset",sc.getQualityPreset()); sc.setQualityPreset("LOW"); log("SCN preset apos set",sc.getQualityPreset())
except Exception as e: log("SCN preset FALHOU",e)
try: sc.setQualityPreset("XYZ")
except Exception as e: log("SCN preset invalido ->",type(e).__name__)
for fn,args in (("play_cutscene",()),("stop_cutscene",()),("skip_cutscene",()),("restart_cutscene",()),("release_cutscene_trigger",("x",)),("play_take",("nada",)),("convertObject",("naoexiste",))):
    try: log("SCN",fn,"->",getattr(sc,fn)(*args))
    except Exception as e: log("SCN",fn,"levanta",type(e).__name__,str(e)[:80])
# KX_GameObject
o=sc.objects[0]
for ob in sc.objects:
    if ob.name!=cam.name: o=ob;break
log("OBJ",o.name)
for n in ("linearVelocity","angularVelocity","localLinearVelocity","parentRecursive","particles","particlesMix","passIndex","isDeformable","activitycullingdistance","animationEventManager","hiddenFromCamera","anisotropicFriction","fragments","net"):
    try: log("OBJ",n,type(getattr(o,n)).__name__,str(getattr(o,n))[:50])
    except Exception as e: log("OBJ",n,"FALHOU",type(e).__name__,str(e)[:70])
for n in ("burstSpeed","useBreakOnCollision","impactImpulse","explosionRadius","dentImpulse","maxDecals","useLightFlash","flashStrength"):
    try: log("OBJ",n,"=",getattr(o,n))
    except Exception as e: log("OBJ",n,"->",type(e).__name__,str(e)[:70])
    try: setattr(o,n,1); log("OBJ set",n,"ok")
    except Exception as e: log("OBJ set",n,"->",type(e).__name__,str(e)[:70])
for fn,args in (("lookAt",([0,1,0],)),("getTurnTo",([1,2,3],)),("getCurvePoints",()),("suspendAnimations",()),("resumeAnimations",()),("setHalfAnimations",(1,)),("is_playing_take",()),("stop_take",()),("play_take",("x",)),("getVehicle",()),("getVehicleMaxRPM",()),("getVehicleGearRatios",()),("getVehicleGearboxType",()),("getVehicleSteeringWheel",()),("setSoftVolume",(0.5,)),("setSoftVolume",(5.0,)),("setSoftDampingCoefficient",(5.0,)),("setCcdMotionThreshold",(500.0,)),("setCcdMotionThreshold",(5.0,)),("strikeLightning",())):
    try: log("OBJ",fn,args,"->",getattr(o,fn)(*args))
    except Exception as e: log("OBJ",fn,args,"levanta",type(e).__name__,str(e)[:90])
open(OUT,"w").write("\n".join(L)); 
