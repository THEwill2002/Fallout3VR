#pragma once
#include <openxr/openxr.h>
#include <cstdio>
#include "scene-log.h"
#include <cstring>
#include <cmath>
class ControllerProbe {
 XrInstance instanceHandle=XR_NULL_HANDLE;
 XrActionSet set=XR_NULL_HANDLE;XrAction pose=XR_NULL_HANDLE,aim=XR_NULL_HANDLE,trigger=XR_NULL_HANDLE,stick=XR_NULL_HANDLE;
 XrAction faceButtons[2]{};
 XrAction squeeze=XR_NULL_HANDLE;bool grabbed[2]{};
 XrSpace spaces[2]{},aimSpaces[2]{};XrPath hands[2]{};bool ready=false;unsigned samples=0;
 static bool ok(XrResult r){return XR_SUCCEEDED(r);}
 XrPosef trackedPose[2]{};bool tracked[2]{};XrPosef aimPose[2]{};bool aimTracked[2]{};
public:
 unsigned buttonsActive[2]{},buttons[2]{};
 float stickValues[2][2]{};bool stickActive[2]{};
 float triggerValues[2]{};
 float triggerValue(unsigned i)const{return i<2?triggerValues[i]:0;}
 bool getAim(unsigned i,XrPosef& out)const{if(i>1||!aimTracked[i])return false;out=aimPose[i];return true;}
 bool get(unsigned i,XrPosef& out)const{if(i>1||!tracked[i])return false;out=trackedPose[i];return true;}
 ~ControllerProbe(){for(auto s:aimSpaces)if(s)xrDestroySpace(s);for(auto s:spaces)if(s)xrDestroySpace(s);if(set)xrDestroyActionSet(set);}
 bool init(XrInstance instance,XrSession session){
  instanceHandle=instance;
  XrActionSetCreateInfo ci{XR_TYPE_ACTION_SET_CREATE_INFO};strcpy_s(ci.actionSetName,"controller_probe");strcpy_s(ci.localizedActionSetName,"VR controller tracking");
  if(!ok(xrCreateActionSet(instance,&ci,&set)))return false;
  if(!ok(xrStringToPath(instance,"/user/hand/left",&hands[0]))||!ok(xrStringToPath(instance,"/user/hand/right",&hands[1])))return false;
  XrActionCreateInfo ai{XR_TYPE_ACTION_CREATE_INFO};ai.actionType=XR_ACTION_TYPE_POSE_INPUT;ai.countSubactionPaths=2;ai.subactionPaths=hands;
  strcpy_s(ai.actionName,"hand_pose");strcpy_s(ai.localizedActionName,"Hand pose");
  if(!ok(xrCreateAction(set,&ai,&pose)))return false;
  strcpy_s(ai.actionName,"aim_pose");strcpy_s(ai.localizedActionName,"Pointing pose");
  if(!ok(xrCreateAction(set,&ai,&aim)))return false;
  ai.actionType=XR_ACTION_TYPE_FLOAT_INPUT;strcpy_s(ai.actionName,"trigger_value");strcpy_s(ai.localizedActionName,"Trigger pressure");
  if(!ok(xrCreateAction(set,&ai,&trigger)))return false;
  strcpy_s(ai.actionName,"grab_value");strcpy_s(ai.localizedActionName,"Grip pressure");
  if(!ok(xrCreateAction(set,&ai,&squeeze)))return false;
  ai.actionType=XR_ACTION_TYPE_VECTOR2F_INPUT;strcpy_s(ai.actionName,"move_stick");strcpy_s(ai.localizedActionName,"Movement thumbstick");
  if(!ok(xrCreateAction(set,&ai,&stick)))return false;
  ai.actionType=XR_ACTION_TYPE_BOOLEAN_INPUT;
  strcpy_s(ai.actionName,"primary_button");strcpy_s(ai.localizedActionName,"Primary button");
  if(!ok(xrCreateAction(set,&ai,&faceButtons[0])))return false;
  strcpy_s(ai.actionName,"secondary_button");strcpy_s(ai.localizedActionName,"Secondary button");
  if(!ok(xrCreateAction(set,&ai,&faceButtons[1])))return false;
  XrPath facePaths[4];const char* faceNames[4]={"/user/hand/left/input/x/click","/user/hand/right/input/a/click","/user/hand/left/input/y/click","/user/hand/right/input/b/click"};
  for(int i=0;i<4;i++)if(!ok(xrStringToPath(instance,faceNames[i],&facePaths[i])))return false;
  XrPath stickBindings[2];
  if(!ok(xrStringToPath(instance,"/user/hand/left/input/thumbstick",&stickBindings[0]))||!ok(xrStringToPath(instance,"/user/hand/right/input/thumbstick",&stickBindings[1])))return false;
  XrPath triggerBindings[2];
  if(!ok(xrStringToPath(instance,"/user/hand/left/input/trigger/value",&triggerBindings[0]))||!ok(xrStringToPath(instance,"/user/hand/right/input/trigger/value",&triggerBindings[1])))return false;
  XrPath aimBindings[2];
  if(!ok(xrStringToPath(instance,"/user/hand/left/input/aim/pose",&aimBindings[0]))||!ok(xrStringToPath(instance,"/user/hand/right/input/aim/pose",&aimBindings[1])))return false;
  XrPath bindings[2],profile;
  XrPath squeezePaths[2];
  if(!ok(xrStringToPath(instance,"/user/hand/left/input/squeeze/value",&squeezePaths[0]))||!ok(xrStringToPath(instance,"/user/hand/right/input/squeeze/value",&squeezePaths[1])))return false;
  if(!ok(xrStringToPath(instance,"/user/hand/left/input/grip/pose",&bindings[0]))||!ok(xrStringToPath(instance,"/user/hand/right/input/grip/pose",&bindings[1])))return false;
  for(auto name:{"/interaction_profiles/oculus/touch_controller","/interaction_profiles/khr/simple_controller"}){
   if(!ok(xrStringToPath(instance,name,&profile)))continue;
   XrActionSuggestedBinding b[14]={{pose,bindings[0]},{pose,bindings[1]},{aim,aimBindings[0]},{aim,aimBindings[1]},{trigger,triggerBindings[0]},{trigger,triggerBindings[1]},{stick,stickBindings[0]},{stick,stickBindings[1]},{faceButtons[0],facePaths[0]},{faceButtons[0],facePaths[1]},{faceButtons[1],facePaths[2]},{faceButtons[1],facePaths[3]},{squeeze,squeezePaths[0]},{squeeze,squeezePaths[1]}};
   XrInteractionProfileSuggestedBinding info{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};info.interactionProfile=profile;info.countSuggestedBindings=strstr(name,"oculus")?14:4;info.suggestedBindings=b;
   ScenePrintf("CONTROLLERS binding=%s result=%d\n",name,xrSuggestInteractionProfileBindings(instance,&info));
  }
  for(unsigned i=0;i<2;i++){
   XrActionSpaceCreateInfo si{XR_TYPE_ACTION_SPACE_CREATE_INFO};si.action=pose;si.subactionPath=hands[i];si.poseInActionSpace.orientation.w=1;
   if(!ok(xrCreateActionSpace(session,&si,&spaces[i])))return false;
   si.action=aim;if(!ok(xrCreateActionSpace(session,&si,&aimSpaces[i])))return false;
  }
  XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};attach.countActionSets=1;attach.actionSets=&set;
  ready=ok(xrAttachSessionActionSets(session,&attach));return ready;
 }
 void sample(XrSession session,XrSpace base,XrTime time){
  buttonsActive[0]=buttonsActive[1]=buttons[0]=buttons[1]=0;
  memset(stickValues,0,sizeof(stickValues));stickActive[0]=stickActive[1]=false;
  triggerValues[0]=triggerValues[1]=0;
  tracked[0]=tracked[1]=false;aimTracked[0]=aimTracked[1]=false;
  if(!ready)return;
  XrActiveActionSet active{set,XR_NULL_PATH};XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};sync.countActiveActionSets=1;sync.activeActionSets=&active;
  XrResult result=xrSyncActions(session,&sync);bool report=(samples++%60)==0;
  if(result!=XR_SUCCESS){if(report)ScenePrintf("CONTROLLERS sync=%d\n",result);return;}
  // Diagnostic profile/binding queries are not needed to sample actions.
  // Keep them out of the headset frame loop (unexpected return code on Razer).
  for(unsigned i=0;i<2;i++){
   XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};get.action=pose;get.subactionPath=hands[i];XrActionStatePose state{XR_TYPE_ACTION_STATE_POSE};
   XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
   XrResult stateResult=xrGetActionStatePose(session,&get,&state);
   XrResult locateResult=XR_ERROR_ACTION_TYPE_MISMATCH;
   if(ok(stateResult)&&state.isActive)locateResult=xrLocateSpace(spaces[i],base,time,&loc);
   bool valid=ok(stateResult)&&state.isActive&&ok(locateResult)&&(loc.locationFlags&15)==15;
   tracked[i]=valid;if(valid)trackedPose[i]=loc.pose;
   XrActionStateGetInfo triggerGet{XR_TYPE_ACTION_STATE_GET_INFO};triggerGet.action=trigger;triggerGet.subactionPath=hands[i];
   XrActionStateFloat triggerState{XR_TYPE_ACTION_STATE_FLOAT};
   XrResult triggerResult=xrGetActionStateFloat(session,&triggerGet,&triggerState);
   if(ok(triggerResult)&&triggerState.isActive&&std::isfinite(triggerState.currentState)&&triggerState.currentState>=0&&triggerState.currentState<=1)triggerValues[i]=triggerState.currentState;
   if(report)ScenePrintf("CONTROLLER_TRIGGER hand=%u result=%d active=%u value=%.4f\n",i,triggerResult,triggerState.isActive,triggerValues[i]);
   XrActionStateGetInfo grabGet{XR_TYPE_ACTION_STATE_GET_INFO};grabGet.action=squeeze;grabGet.subactionPath=hands[i];XrActionStateFloat grabState{XR_TYPE_ACTION_STATE_FLOAT};
   if(ok(xrGetActionStateFloat(session,&grabGet,&grabState))&&grabState.isActive&&std::isfinite(grabState.currentState)){
    buttonsActive[i]|=4;grabbed[i]=grabState.currentState>(grabbed[i]?.35f:.65f);if(grabbed[i])buttons[i]|=4;
   }else grabbed[i]=false;
   for(unsigned button=0;button<2;button++){
    XrActionStateGetInfo buttonGet{XR_TYPE_ACTION_STATE_GET_INFO};buttonGet.action=faceButtons[button];buttonGet.subactionPath=hands[i];
    XrActionStateBoolean buttonState{XR_TYPE_ACTION_STATE_BOOLEAN};
    if(ok(xrGetActionStateBoolean(session,&buttonGet,&buttonState))&&buttonState.isActive){buttonsActive[i]|=1u<<button;if(buttonState.currentState)buttons[i]|=1u<<button;}
   }
   if(report)ScenePrintf("CONTROLLER_BUTTONS hand=%u active=%u pressed=%u\n",i,buttonsActive[i],buttons[i]);
   XrActionStateGetInfo stickGet{XR_TYPE_ACTION_STATE_GET_INFO};stickGet.action=stick;stickGet.subactionPath=hands[i];
   XrActionStateVector2f stickState{XR_TYPE_ACTION_STATE_VECTOR2F};
   if(ok(xrGetActionStateVector2f(session,&stickGet,&stickState))&&stickState.isActive&&std::isfinite(stickState.currentState.x)&&std::isfinite(stickState.currentState.y)&&std::fabs(stickState.currentState.x)<=1&&std::fabs(stickState.currentState.y)<=1){
    stickActive[i]=true;stickValues[i][0]=stickState.currentState.x;stickValues[i][1]=stickState.currentState.y;
   }
   if(report)ScenePrintf("CONTROLLER_STICK hand=%u active=%u xy=%.4f,%.4f\n",i,stickActive[i]?1:0,stickValues[i][0],stickValues[i][1]);
   XrActionStateGetInfo aimGet{XR_TYPE_ACTION_STATE_GET_INFO};aimGet.action=aim;aimGet.subactionPath=hands[i];
   XrActionStatePose aimState{XR_TYPE_ACTION_STATE_POSE};XrSpaceLocation aimLoc{XR_TYPE_SPACE_LOCATION};
   aimTracked[i]=ok(xrGetActionStatePose(session,&aimGet,&aimState))&&aimState.isActive&&ok(xrLocateSpace(aimSpaces[i],base,time,&aimLoc))&&(aimLoc.locationFlags&15)==15;
   if(aimTracked[i])aimPose[i]=aimLoc.pose;
   if(report)ScenePrintf("CONTROLLER_AIM hand=%u valid=%u p=%.5f,%.5f,%.5f q=%.5f,%.5f,%.5f,%.5f\n",i,aimTracked[i]?1:0,aimLoc.pose.position.x,aimLoc.pose.position.y,aimLoc.pose.position.z,aimLoc.pose.orientation.x,aimLoc.pose.orientation.y,aimLoc.pose.orientation.z,aimLoc.pose.orientation.w);
   if(report)ScenePrintf("CONTROLLER_STATE hand=%u result=%d active=%u locateAttempted=%u locateResult=%d\n",i,stateResult,state.isActive,ok(stateResult)&&state.isActive?1:0,locateResult);
   if(report)ScenePrintf("CONTROLLER hand=%u valid=%u flags=%llu p=%.5f,%.5f,%.5f q=%.5f,%.5f,%.5f,%.5f\n",i,valid?1:0,static_cast<unsigned long long>(loc.locationFlags),loc.pose.position.x,loc.pose.position.y,loc.pose.position.z,loc.pose.orientation.x,loc.pose.orientation.y,loc.pose.orientation.z,loc.pose.orientation.w);
  }
 }
};





