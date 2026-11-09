#pragma once
#include <d3d9.h>
#include <wrl/client.h>
#include <vector>
// Track the actual depth texture sampled by a verified water pixel shader.
// Dimensions alone cannot distinguish it from shadow or reflection targets.
class WaterDepthTargets {
 struct Entry {Microsoft::WRL::ComPtr<IDirect3DTexture9> texture;Microsoft::WRL::ComPtr<IDirect3DSurface9> surface;bool corrected=false;};
 std::vector<Entry> entries;
public:
 unsigned long long correctedDraws=0;
 void clear(){entries.clear();}
 void beginFrame(){for(auto& e:entries)e.corrected=false;}
 void observe(IDirect3DTexture9* texture){
  if(!texture)return;for(auto& e:entries)if(e.texture.Get()==texture)return;
  D3DSURFACE_DESC desc{};if(FAILED(texture->GetLevelDesc(0,&desc))||!(desc.Usage&D3DUSAGE_RENDERTARGET))return;
  Entry e;e.texture=texture;if(FAILED(texture->GetSurfaceLevel(0,&e.surface)))return;
  if(entries.size()>=8)entries.clear();entries.push_back(e);
 }
 bool contains(IDirect3DSurface9* surface)const{for(const auto& e:entries)if(e.surface.Get()==surface)return true;return false;}
 void corrected(IDirect3DSurface9* surface){for(auto& e:entries)if(e.surface.Get()==surface){e.corrected=true;++correctedDraws;return;}}
 bool inVR(IDirect3DTexture9* texture)const{for(const auto& e:entries)if(e.texture.Get()==texture)return e.corrected;return false;}
 size_t size()const{return entries.size();}
};
inline WaterDepthTargets& WaterDepth(){static thread_local WaterDepthTargets targets;return targets;}
