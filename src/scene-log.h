#pragma once
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
// Diagnostic output must never wait for PowerShell's redirected stdout pipe.
// A bounded queue drops logs under backpressure instead of stalling XR frames.
class SceneLogQueue {
 struct Line {char text[2048]{};};
 std::array<Line,128> lines{};
 size_t head=0,count=0;bool stopping=false;
 std::mutex mutex;std::condition_variable wake;
 void (*sink)(const char*);
 std::thread worker;
 static void stdoutSink(const char* s){std::fputs(s,stdout);std::fflush(stdout);}
 void run(){
  for(;;){
   Line line;
   {std::unique_lock<std::mutex> lock(mutex);wake.wait(lock,[&]{return stopping||count;});
    if(!count&&stopping)return;
    line=lines[head];head=(head+1)%lines.size();--count;
   }
   sink(line.text);
  }
 }
public:
 std::atomic<unsigned long long> dropped{0};
 explicit SceneLogQueue(void (*output)(const char*)=stdoutSink):sink(output),worker([this]{run();}){}
 ~SceneLogQueue(){ {std::lock_guard<std::mutex> lock(mutex);stopping=true;}wake.notify_one();worker.join(); }
 bool submit(const char* text){
  std::unique_lock<std::mutex> lock(mutex,std::try_to_lock);
  if(!lock.owns_lock()||count==lines.size()){++dropped;return false;}
  auto& line=lines[(head+count)%lines.size()];
  strncpy_s(line.text,text,_TRUNCATE);++count;lock.unlock();wake.notify_one();return true;
 }
};
inline SceneLogQueue& SceneLogger(){static SceneLogQueue log;return log;}
inline void ScenePrintf(const char* format,...){
 char text[2048];va_list args;va_start(args,format);vsnprintf_s(text,sizeof(text),_TRUNCATE,format,args);va_end(args);
 SceneLogger().submit(text);
}
inline void ScenePuts(const char* text){ScenePrintf("%s\n",text);}
