#pragma once
#include <d3d9.h>
#include <wrl/client.h>
#include <vector>
#include <cmath>
#include <cstring>
// Preview restricted to the support-hand mesh observed in the user's captures.
// Never classify a hand from a shader alone: actors share these shaders.
struct LeftHandMesh {
 float weights[18][4]{};
 bool rightArm=false;bool glove=false,sleeve=false,arm=false;unsigned armBone=0;
 static bool capturedBody(unsigned size,unsigned hash){
  // RC20 F8: additional body/garment pieces alongside separately recognized palms.
  // Exact size + fingerprint, used exclusively in the first-person pass.
  if((size==5456&&hash==0xdbe6759cu)||(size==6600&&hash==0xfdd5e71bu)||(size==36080&&hash==0x20a9c45au)||(size==18920&&hash==0xf3d750b4u)||(size==18920&&hash==0xe49676e2u)||(size==146960&&hash==0x2f9804bfu)||(size==34760&&hash==0x3a9ac74eu)||(size==27808&&hash==0x1dac7ba3u)||(size==6424&&hash==0x4fd8913eu)||(size==6248&&hash==0xc27ac8e7u)||(size==21912&&hash==0xf47f731eu)||(size==4664&&hash==0x7553a893u)||(size==7304&&hash==0x8ee11d4au)||(size==259416&&hash==0x1ca6bcb8u))return true;

  // Exact local F8 fingerprints from the Vault test. Suppression is applied
  // only in the narrow first-person pass, never to world actors.
  if((size==4136&&hash==0xae699a5eu)||(size==1760&&hash==0xaac0199cu)||(size==9416&&hash==0x1236bf17u)||(size==6952&&hash==0xb9975a21u)||(size==5456&&hash==0xaeb3da92u)||(size==5456&&hash==0xa0ddebadu)||(size==13904&&hash==0xac23cfbfu)||(size==6336&&hash==0xe1c8ea2au)||(size==5544&&hash==0x64889627u)||(size==21032&&hash==0x2b450c06u)||(size==8272&&hash==0xb358a184u))return true;
  return (size==174064&&hash==0x6b9b8c23u)||(size==39952&&hash==0x613d7840u)||
   (size==16456&&hash==0x05f5d91fu)||(size==8888&&hash==0x07b8b254u)||
   (size==10296&&hash==0xac1345e9u)||(size==2728&&hash==0x3ce35a11u)||
   (size==2112&&(hash==0x84daa551u||hash==0x07ccf3a0u))||
   (size==6776&&hash==0x09c1ce13u)||
   (size==14872&&hash==0xe6c3ebecu)||(size==9768&&hash==0x4ff81ef5u)||
   (size==2904&&hash==0xed1ecf53u)||(size==8888&&hash==0x7c7268bfu)||
   (size==3872&&hash==0xbc72b734u)||(size==5016&&hash==0xf3e6d7a5u)||
   (size==24112&&hash==0xfa9157e2u);
 }
 static bool supportedSize(unsigned size){return size==4664||size==5456||size==6248||size==6424||size==6600||size==7304||size==18920||size==21912||size==27808||size==34760||size==36080||size==146960||size==259416||size==1760||size==4136||size==5456||size==5544||size==6336||size==6952||size==8272||size==9416||size==13904||size==21032||size==14872||size==9768||size==2904||size==3872||size==24112||size==174064||size==39952||size==16456||size==10296||size==2728||size==2112||size==6776||size==8888||size==1672||size==16720||size==44704||size==46112||size==7920||size==6864||size==5016||size==5280;}
 bool decode(const unsigned char* bytes,unsigned size){
  if(!bytes||!supportedSize(size))return false;
  unsigned hash=2166136261u;for(unsigned i=0;i<size;i++)hash=(hash^bytes[i])*16777619u;
  if(capturedBody(size,hash)){rightArm=true;return true;}
  if((size==16720&&hash==0xf255de68u)||(size==8888&&hash==0x054a8f4bu)||(size==1672&&hash==0x24bce127u)){rightArm=true;return true;}
  if((size==6864&&hash==0xb2e3ca2cu)||(size==5016&&hash==0x2975143fu)||(size==5280&&hash==0xad3fc7f2u)){
   // Left-only garment parts. The distal bone is palette 4, remapped to 1
   // in the short palette. No unused/stale shader constants are sampled.
   memset(weights,0,sizeof(weights));glove=false;sleeve=true;arm=true;armBone=size==5280?1:4;
   weights[armBone][0]=-48.60766723f;weights[armBone][1]=1.40167004f;weights[armBone][2]=24.68078635f;weights[armBone][3]=1;
   return true;
  }
  if(size==7920&&hash==0x3307d230u){
   // Wrist garment, palette bone 2. Palm anchor fitted and replay-checked
   // against the glove in 14 captures; not the garment's own centroid.
   memset(weights,0,sizeof(weights));glove=false;sleeve=true;arm=false;
   weights[2][0]=-48.87690943f;weights[2][1]=1.63653046f;weights[2][2]=82.32359544f;weights[2][3]=1;
   return true;
  }
  bool isGlove=size==46112&&hash==0x2bf8e20cu;
  if(!isGlove&&!(size==44704&&hash==0xc153653eu))return false;
  float sums[18][4]{};
  for(unsigned i=0;i<size;i+=88){
   float p[4]{},w[4]{};memcpy(p,bytes+i,12);p[3]=1;memcpy(w,bytes+i+12,12);w[3]=1-w[0]-w[1]-w[2];
   for(int k=0;k<4;k++){
    unsigned bone=bytes[i+24+k];if(bone>=18||!std::isfinite(w[k])||w[k]<-0.001f||w[k]>1.001f)return false;
    for(int j=0;j<4;j++){if(!std::isfinite(p[j]))return false;sums[bone][j]+=w[k]*p[j]/static_cast<float>(size/88);}
   }
  }
  memcpy(weights,sums,sizeof(weights));glove=isGlove;sleeve=false;arm=false;return true;
 }
 // The captured glove and fingertips use the same skeleton with different
 // palette indices. Reuse ONE palm centroid, preserving their relative fit.
 bool fingertipAnchor(LeftHandMesh& out)const{
  if(!glove)return false;
  for(int b=14;b<18;b++)for(float w:weights[b])if(w!=0)return false;
  static constexpr unsigned map[14]={0,1,2,3,5,6,8,9,11,12,13,14,15,16};
  out=LeftHandMesh{};
  for(unsigned b=0;b<14;b++)memcpy(out.weights[map[b]],weights[b],sizeof(weights[b]));
  return true;
 }
 bool orientation(const float* bones,const float* m,const float* p,const float* target,float out[9],const float* rigidBasis=nullptr)const{
  // Anatomical thumb/finger frame measured from the known glove. Both garment
  // and glove bind frames map to the same palm frame, despite mirrored bind axes.
  const float palmLocal[9]={.49433427f,-.76499551f,.41286121f,-.76328321f,-.15467617f,.62730623f,.41601859f,.62521681f,.66035712f};
  const float armLocal[9]={-.58260001f,-.59248200f,.55632370f,.11224819f,.61928871f,.77706105f,.80498797f,-.51514845f,.29430722f};
  const float* local=rigidBasis?rigidBasis:arm?armLocal:palmLocal;
  if(p[0]<=0||p[5]<=0)return false;
  unsigned bone=rigidBasis?0:arm?armBone:sleeve?2:1;float camera[9]{},basis[9]{};
  for(int j=0;j<3;j++){
   float clip[4]{};for(int r=0;r<4;r++)for(int k=0;k<3;k++)clip[r]+=m[r*4+k]*bones[bone*12+k*4+j];
   camera[j]=(clip[0]-p[8]*clip[3])/p[0];camera[3+j]=(clip[1]-p[9]*clip[3])/p[5];camera[6+j]=clip[3];
  }
  for(int r=0;r<3;r++)for(int c=0;c<3;c++)for(int k=0;k<3;k++)basis[r*3+c]+=camera[r*3+k]*local[k*3+c]*(sleeve&&!arm&&k>0?-1.f:1.f);
  float x[3]={basis[0],basis[3],basis[6]},y[3]={basis[1],basis[4],basis[7]};
  auto normalize=[](float* v){float n=0;for(int i=0;i<3;i++)n+=v[i]*v[i];if(!std::isfinite(n)||n<0.000001f)return false;n=1/std::sqrt(n);for(int i=0;i<3;i++)v[i]*=n;return true;};
  if(!normalize(y))return false;float dot=0;for(int i=0;i<3;i++)dot+=x[i]*y[i];for(int i=0;i<3;i++)x[i]-=dot*y[i];if(!normalize(x))return false;
  float z[3]={x[1]*y[2]-x[2]*y[1],x[2]*y[0]-x[0]*y[2],x[0]*y[1]-x[1]*y[0]};
  for(int i=0;i<3;i++){basis[i*3]=x[i];basis[i*3+1]=y[i];basis[i*3+2]=z[i];}
  float result[9]{};for(int r=0;r<3;r++)for(int c=0;c<3;c++)for(int k=0;k<3;k++)result[r*3+c]+=target[r*3+k]*basis[c*3+k];
  for(float v:result)if(!std::isfinite(v)||std::fabs(v)>1.01f)return false;
  memcpy(out,result,sizeof(result));return true;
 }
 bool centre(const float* bones,const float* m,const float* projection,float out[3])const{
  float skinned[4]={0,0,0,1};
  // Unused palette registers can contain NaNs (laser-rifle F8). Zero influence
  // must not sample them: IEEE zero * NaN would invalidate the whole palm.
  for(unsigned b=0;b<18;b++)for(int r=0;r<3;r++)for(int j=0;j<4;j++)if(weights[b][j]!=0)skinned[r]+=bones[b*12+r*4+j]*weights[b][j];
  float clip[4]{};for(int r=0;r<4;r++)for(int j=0;j<4;j++)clip[r]+=m[r*4+j]*skinned[j];
  if(projection[0]<=0||projection[5]<=0)return false;
  out[0]=(clip[0]-projection[8]*clip[3])/projection[0];out[1]=(clip[1]-projection[9]*clip[3])/projection[5];out[2]=clip[3];
  for(int j=0;j<3;j++)if(!std::isfinite(out[j])||std::fabs(out[j])>200)return false;
  return true;
 }
};
class LeftHandMeshCache {
 struct Entry {Microsoft::WRL::ComPtr<IDirect3DVertexBuffer9> buffer;LeftHandMesh mesh;bool matched=false;};
 std::vector<Entry> entries;
 LeftHandMesh sharedFingertipAnchor;bool sharedReady=false;
public:
 void clear(){entries.clear();sharedReady=false;}
 const LeftHandMesh& anchor(const LeftHandMesh& mesh)const{return !mesh.glove&&!mesh.sleeve&&sharedReady?sharedFingertipAnchor:mesh;}
 const LeftHandMesh* get(IDirect3DDevice9* d){
  Microsoft::WRL::ComPtr<IDirect3DVertexBuffer9> buffer;UINT offset=0,stride=0;
  if(FAILED(d->GetStreamSource(0,&buffer,&offset,&stride))||!buffer||offset||stride!=88)return nullptr;
  for(auto& e:entries)if(e.buffer.Get()==buffer.Get())return e.matched?&e.mesh:nullptr;
  if(entries.size()>=64)clear();Entry e;e.buffer=buffer;
  D3DVERTEXBUFFER_DESC desc{};void* bytes=nullptr;
  if(SUCCEEDED(buffer->GetDesc(&desc))&&LeftHandMesh::supportedSize(desc.Size)&&SUCCEEDED(buffer->Lock(0,desc.Size,&bytes,D3DLOCK_READONLY))){
   e.matched=e.mesh.decode(static_cast<unsigned char*>(bytes),desc.Size);buffer->Unlock();
  }
  if(e.matched&&e.mesh.glove)sharedReady=e.mesh.fingertipAnchor(sharedFingertipAnchor);
  entries.push_back(e);return entries.back().matched?&entries.back().mesh:nullptr;
 }
};
inline LeftHandMeshCache& LeftMeshCache(){static thread_local LeftHandMeshCache cache;return cache;}
inline void LeftHandOffset(const float* centre,const float* target,const float* rotation,float out[3]){
 for(int r=0;r<3;r++){out[r]=target[r];for(int k=0;k<3;k++)out[r]-=rotation[r*3+k]*centre[k];}
}
// Model-local proper rotations, post-multiplied so the correction follows the
// hand rather than turning around a fixed world axis. No mirror/negative scale.
inline void LeftHandModelOrientation(float matrix[9],unsigned preset){
 static constexpr float signs[4][3]={{-1,-1,1},{1,-1,-1},{-1,1,-1},{1,1,1}};
 for(unsigned r=0;r<3;r++)for(unsigned c=0;c<3;c++)matrix[r*3+c]*=signs[preset%4][c];
}
