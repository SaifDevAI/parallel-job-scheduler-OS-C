#include <napi.h>
#include "core.h"
#include <cstring>
#include <string>
/* This small C++ wrapper is needed by node-addon-api AsyncWorker. OS logic is C. */
class Work : public Napi::AsyncWorker {
public:
    Napi::Promise::Deferred promise;
    Napi::Reference<Napi::Buffer<unsigned char>> buffer;
    unsigned char *data=nullptr; size_t len=0;
    Counts counts={}; std::string kind; int unsafe=0,safe=0,maximum=0;
    Work(Napi::Env env,std::string name):Napi::AsyncWorker(env),promise(Napi::Promise::Deferred::New(env)),kind(name){}
    ~Work(){free_counts(&counts);}
    void Execute() override {
        if(kind=="text") { if(analyze(data,len,&counts)) SetError("C text analysis failed or distinct-word limit exceeded"); }
        else if(kind=="mutex") mutex_demo(&unsafe,&safe);
        else {maximum=semaphore_demo();if(maximum<0)SetError("Semaphore demo failed");}
    }
    void OnOK() override {
        Napi::Env env=Env();
        if(kind=="semaphore") {promise.Resolve(Napi::Number::New(env,maximum));return;}
        Napi::Object result=Napi::Object::New(env);
        if(kind=="mutex") {result.Set("unsafe",unsafe);result.Set("safe",safe);}
        else {
            result.Set("words",Napi::Number::New(env,counts.words));result.Set("chars",Napi::Number::New(env,counts.chars));
            result.Set("sentences",Napi::Number::New(env,counts.sentences));result.Set("paragraphs",Napi::Number::New(env,counts.paragraphs));
            Napi::Array words=Napi::Array::New(env,counts.n);
            for(int i=0;i<counts.n;i++){auto item=Napi::Object::New(env);item.Set("word",counts.top[i].word);item.Set("count",Napi::Number::New(env,counts.top[i].count));words.Set(i,item);}
            result.Set("topWords",words);
        }
        promise.Resolve(result);
    }
    void OnError(const Napi::Error &error) override {promise.Reject(error.Value());}
};
static Napi::Value Analyze(const Napi::CallbackInfo &info){
    auto env=info.Env();if(info.Length()!=1||!info[0].IsBuffer())throw Napi::TypeError::New(env,"Expected one Buffer");
    auto work=new Work(env,"text");auto b=info[0].As<Napi::Buffer<unsigned char>>();work->buffer=Napi::Persistent(b);
    void *ptr;size_t len;
    if(napi_get_buffer_info(env,b,&ptr,&len)!=napi_ok){delete work;throw Napi::Error::New(env,"Buffer access failed");}
    work->data=static_cast<unsigned char*>(ptr);work->len=len;work->Queue();return work->promise.Promise();
}
static Napi::Value Mutex(const Napi::CallbackInfo &info){auto w=new Work(info.Env(),"mutex");w->Queue();return w->promise.Promise();}
static Napi::Value Semaphore(const Napi::CallbackInfo &info){auto w=new Work(info.Env(),"semaphore");w->Queue();return w->promise.Promise();}
static int integer(Napi::Env env,Napi::Value v,int low,int high){if(!v.IsNumber())throw Napi::TypeError::New(env,"Expected an integer");double n=v.As<Napi::Number>().DoubleValue();if(!(n>=low&&n<=high)||n!=(int)n)throw Napi::RangeError::New(env,"Integer outside allowed range");return (int)n;}
static Napi::Value Schedule(const Napi::CallbackInfo &info){
    auto env=info.Env();if(info.Length()<2||!info[0].IsArray()||!info[1].IsString())throw Napi::TypeError::New(env,"Expected jobs and algorithm");
    auto jobs=info[0].As<Napi::Array>();int n=jobs.Length();if(n<1||n>MAX_JOBS)throw Napi::RangeError::New(env,"Use 1 to 256 jobs");
    std::string name=info[1].As<Napi::String>();int alg=name=="FCFS"?0:name=="SJF"?1:name=="RR"?2:-1;
    if(alg<0)throw Napi::TypeError::New(env,"Use FCFS, SJF or RR");
    int quantum=info.Length()>2?integer(env,info[2],1,100000):2;
    int at[MAX_JOBS],bt[MAX_JOBS],order[100000],wt[MAX_JOBS],tat[MAX_JOBS];int sum=0;
    for(int i=0;i<n;i++){if(!jobs.Get(i).IsObject())throw Napi::TypeError::New(env,"Expected a job object");auto j=jobs.Get(i).As<Napi::Object>();at[i]=j.Has("arrival")?integer(env,j.Get("arrival"),0,1000000):0;bt[i]=integer(env,j.Get("burst"),1,10000);sum+=bt[i];}
    if(sum>90000)throw Napi::RangeError::New(env,"Total burst limit is 90000");
    int count=schedule_core(n,at,bt,alg,quantum,order,wt,tat);if(count<0)throw Napi::Error::New(env,"Schedule capacity exceeded");
    auto result=Napi::Object::New(env);auto sequence=Napi::Array::New(env,count),rows=Napi::Array::New(env,n);double avg=0;
    for(int i=0;i<count;i++)sequence.Set(i,order[i]);
    for(int i=0;i<n;i++){auto row=Napi::Object::New(env);row.Set("id",i);row.Set("arrival",at[i]);row.Set("burst",bt[i]);row.Set("waiting",wt[i]);row.Set("turnaround",tat[i]);rows.Set(i,row);avg+=wt[i];}
    result.Set("firstTurn",alg==2?turn_size(bt[order[0]],quantum):bt[order[0]]);result.Set("order",sequence);result.Set("jobs",rows);result.Set("averageWT",avg/n);return result;
}
static Napi::Value Deadlock(const Napi::CallbackInfo &info){
    auto env=info.Env();if(info.Length()!=3||!info[0].IsArray()||!info[1].IsArray()||!info[2].IsArray())throw Napi::TypeError::New(env,"Expected alloc, request, total arrays");
    auto alloc=info[0].As<Napi::Array>(),req=info[1].As<Napi::Array>(),total=info[2].As<Napi::Array>();int n=alloc.Length(),m=total.Length();
    if(n<1||n>MAX_JOBS||m<1||m>MAX_RES||req.Length()!=(unsigned)n)throw Napi::RangeError::New(env,"Invalid matrix dimensions");
    int a[MAX_JOBS][MAX_RES]={},q[MAX_JOBS][MAX_RES]={},r[MAX_RES],dead[MAX_JOBS];
    for(int j=0;j<m;j++)r[j]=integer(env,total.Get(j),0,1000000);
    for(int i=0;i<n;i++){if(!alloc.Get(i).IsArray()||!req.Get(i).IsArray())throw Napi::TypeError::New(env,"Expected matrix rows");auto ar=alloc.Get(i).As<Napi::Array>(),qr=req.Get(i).As<Napi::Array>();if(ar.Length()!=(unsigned)m||qr.Length()!=(unsigned)m)throw Napi::RangeError::New(env,"Invalid row width");for(int j=0;j<m;j++){a[i][j]=integer(env,ar.Get(j),0,1000000);q[i][j]=integer(env,qr.Get(j),0,1000000);}}
    int count=detect(n,m,a,q,r,dead);if(count<0)throw Napi::RangeError::New(env,"Allocations exceed total resources");
    auto out=Napi::Object::New(env);auto list=Napi::Array::New(env,count);for(int i=0;i<count;i++)list.Set(i,dead[i]);out.Set("deadlocked",list);out.Set("message",count?"Deadlock detected":"No Deadlock possible");return out;
}
static Napi::Object Init(Napi::Env env,Napi::Object exports){env.AddCleanupHook([](){pool_shutdown();});exports.Set("analyzeChunk",Napi::Function::New(env,Analyze));exports.Set("mutexDemo",Napi::Function::New(env,Mutex));exports.Set("semaphoreDemo",Napi::Function::New(env,Semaphore));exports.Set("schedule",Napi::Function::New(env,Schedule));exports.Set("detectDeadlock",Napi::Function::New(env,Deadlock));return exports;}
NODE_API_MODULE(os_core,Init)
