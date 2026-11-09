#pragma once
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
namespace mvp_detail {
inline constexpr char axes[]="xyzw";
inline std::string trim(const std::string& s){
 auto a=s.find_first_not_of(" \t\r");if(a==std::string::npos)return {};
 return s.substr(a,s.find_last_not_of(" \t\r")-a+1);
}
struct Operand {char bank=0;unsigned index=0;std::string mask;};
// No modifiers or relative addressing in a proven projection/copy operand.
inline Operand operand(const std::string& s){
 Operand o;size_t end=0;
 if(s.compare(0,4,"oPos")==0){o.bank='o';end=4;}
 else if(s.size()>1&&(s[0]=='r'||s[0]=='v'||s[0]=='c')){
  o.bank=s[0];end=1;
  if(s[end]<'0'||s[end]>'9')return {};
  while(end<s.size()&&s[end]>='0'&&s[end]<='9'){
   o.index=o.index*10+static_cast<unsigned>(s[end++]-'0');if(o.index>255)return {};
  }
  if((o.bank=='r'&&o.index>=32)||(o.bank=='v'&&o.index>=16))return {};
 }else return {};
 if(end==s.size())return o;
 if(s[end++]!='.'||end==s.size()||s.size()-end>4)return {};
 o.mask=s.substr(end);for(char c:o.mask)if(!strchr(axes,c))return {};
 return o;
}
inline unsigned writeMask(const Operand& o){
 if(o.mask.empty())return 15;
 unsigned mask=0;int previous=-1;
 for(char c:o.mask){int axis=static_cast<int>(strchr(axes,c)-axes);if(axis<=previous)return 0;previous=axis;mask|=1u<<axis;}
 return mask;
}
struct Value {int row=-1;std::string source;unsigned version=0;};
}
// Unknown SM1/2 materials must prove that final oPos is the named MVP applied
// to ONE unmodified source vector. Follow component copies through temporary
// registers (wind/fog variants), but reject nonlinear or conditional outputs.
// Analysis runs only on a shader-cache miss, never on each draw.
inline int VerifiedMvpRegister(const char* text){
 using namespace mvp_detail;
 if(!text||!strstr(text,"row_major float4x4 ModelViewProj;"))return -1;
 unsigned reg=999,size=0;bool declared=false,version=false;
 Value temp[32][4],position[4];unsigned generations[32]{};
 std::string code(text);size_t cursor=0;
 while(cursor<code.size()){
  size_t end=code.find('\n',cursor);if(end==std::string::npos)end=code.size();
  std::string line=code.substr(cursor,end-cursor);cursor=end+1;
  unsigned r=0,n=0;
  if(sscanf_s(line.c_str()," // ModelViewProj c%u %u",&r,&n)==2){if(declared)return -1;reg=r;size=n;declared=true;}
  auto comment=line.find("//");if(comment!=std::string::npos)line.erase(comment);line=trim(line);if(line.empty())continue;
  if(line=="vs_1_1"||line=="vs_2_0"){if(version)return -1;version=true;continue;}
  if(!version||!declared||size!=4||(reg!=0&&reg!=1&&reg!=9))return -1;
  auto space=line.find_first_of(" \t");std::string op=line.substr(0,space);
  if(op.compare(0,4,"dcl_")==0)continue;
  std::vector<std::string> args;
  if(space!=std::string::npos){size_t start=space+1;while(start<line.size()){
   auto comma=line.find(',',start);if(comma==std::string::npos)comma=line.size();
   args.push_back(trim(line.substr(start,comma-start)));start=comma+1;
  }}
  if(op=="def"||op=="defi"||op=="defb"){
   if(args.empty())return -1;auto d=operand(args[0]);if(d.bank=='c'&&d.index>=reg&&d.index<reg+4)return -1;continue;
  }
  // Only straight-line arithmetic. Predication, loops and calls invalidate
  // the proof; accepting one branch could otherwise hide missing geometry.
  auto suffix=op.find('_');std::string base=op.substr(0,suffix);
  const std::string arithmetic=" mov add sub mad mul rcp rsq dp3 dp4 min max slt sge exp log lit dst lrp frc m4x4 m4x3 m3x4 m3x3 m3x2 pow crs sgn abs nrm sincos mova expp logp ";
  if(arithmetic.find(" "+base+" ")==std::string::npos||args.empty())return -1;
  auto dest=operand(args[0]);
  if(!dest.bank){
   // Other output/address registers do not alias rN or oPos.
   if(args[0].compare(0,2,"oT")!=0&&args[0].compare(0,2,"oD")!=0&&args[0].compare(0,4,"oFog")!=0&&args[0].compare(0,4,"oPts")!=0&&args[0].compare(0,2,"a0")!=0)return -1;
   continue;
  }
  if(dest.bank!='r'&&dest.bank!='o')return -1;
  unsigned mask=writeMask(dest);if(!mask)return -1;
  Value values[4]; // Default unknown; any unproven write destroys provenance.
  if(op=="dp4"&&args.size()==3){
   auto c=operand(args[1]),src=operand(args[2]);std::string source=args[2];
   if(c.bank!='c'){c=operand(args[2]);src=operand(args[1]);source=args[1];}
   if(c.bank=='c'&&c.mask.empty()&&c.index>=reg&&c.index<reg+4&&(src.bank=='r'||src.bank=='v')){
    Value value{static_cast<int>(c.index-reg),source,src.bank=='r'?generations[src.index]:0};
    for(auto& v:values)v=value;
   }
  }else if(op=="mov"&&args.size()==2){
   auto src=operand(args[1]);
   if(src.bank=='r'){
    if(src.mask.empty())for(int i=0;i<4;i++)values[i]=temp[src.index][i];
    else if(src.mask.size()==1||src.mask.size()==4)for(unsigned i=0;i<4;i++)values[i]=temp[src.index][strchr(axes,src.mask[src.mask.size()==1?0:i])-axes];
   }
  }
  auto output=dest.bank=='r'?temp[dest.index]:position;
  for(unsigned i=0;i<4;i++)if(mask&(1u<<i))output[i]=values[i];
  if(dest.bank=='r')++generations[dest.index];
 }
 if(!version||!declared||size!=4)return -1;
 for(int i=0;i<4;i++)if(position[i].row!=i||position[i].source!=position[0].source||position[i].version!=position[0].version)return -1;
 return static_cast<int>(reg);
}
