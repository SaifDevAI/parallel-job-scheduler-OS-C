#include <napi.h>
#include "core.h"
#include <string>

/* Thin C++ adapter: all counting and OS algorithms remain in C. */
struct ScheduleInput {
    int n = 0, algorithm = 0, quantum = 2;
    int at[MAX_JOBS] = {}, bt[MAX_JOBS] = {}, nonPreemptive[MAX_JOBS] = {};
};
struct ScheduleOutput {
    int count = 0, order[100000], wt[MAX_JOBS], tat[MAX_JOBS];
};
struct DeadlockInput {
    int n = 0, m = 0, count = 0;
    int alloc[MAX_JOBS][MAX_RES] = {}, request[MAX_JOBS][MAX_RES] = {};
    int total[MAX_RES] = {}, dead[MAX_JOBS] = {};
};
static int integer(Napi::Env env, Napi::Value value, int low, int high) {
    if (!value.IsNumber()) throw Napi::TypeError::New(env, "Expected an integer");
    double n = value.As<Napi::Number>().DoubleValue();
    if (!(n >= low && n <= high) || n != (int)n)
        throw Napi::RangeError::New(env, "Integer outside allowed range");
    return (int)n;
}
static ScheduleInput read_schedule(const Napi::CallbackInfo &info) {
    auto env = info.Env();
    if (info.Length() < 2 || !info[0].IsArray() || !info[1].IsString())
        throw Napi::TypeError::New(env, "Expected jobs and algorithm");
    ScheduleInput input;
    auto jobs = info[0].As<Napi::Array>(); input.n = jobs.Length();
    if (input.n < 1 || input.n > MAX_JOBS)
        throw Napi::RangeError::New(env, "Use 1 to 256 jobs");
    std::string name = info[1].As<Napi::String>();
    input.algorithm = name == "FCFS" ? 0 : name == "SJF" ? 1 : name == "RR" ? 2 : -1;
    if (input.algorithm < 0) throw Napi::TypeError::New(env, "Use FCFS, SJF or RR");
    if (info.Length() > 2) input.quantum = integer(env, info[2], 1, 100000);
    int sum = 0;
    for (int i = 0; i < input.n; i++) {
        if (!jobs.Get(i).IsObject()) throw Napi::TypeError::New(env, "Expected a job object");
        auto job = jobs.Get(i).As<Napi::Object>();
        input.at[i] = job.Has("arrival") ? integer(env, job.Get("arrival"), 0, 1000000) : 0;
        input.bt[i] = integer(env, job.Get("burst"), 1, 10000);
        if (job.Has("nonPreemptive")) {
            if (!job.Get("nonPreemptive").IsBoolean())
                throw Napi::TypeError::New(env, "nonPreemptive must be boolean");
            input.nonPreemptive[i] = job.Get("nonPreemptive").As<Napi::Boolean>().Value();
        }
        sum += input.bt[i];
    }
    if (sum > 90000) throw Napi::RangeError::New(env, "Total burst limit is 90000");
    return input;
}
static int run_schedule(const ScheduleInput &input, ScheduleOutput &out) {
    out.count = schedule_jobs(input.n, input.at, input.bt, input.nonPreemptive, input.algorithm,
        input.quantum, out.order, out.wt, out.tat);
    return out.count < 0 ? -1 : 0;
}
static Napi::Object schedule_result(Napi::Env env, const ScheduleInput &input, const ScheduleOutput &out) {
    auto result = Napi::Object::New(env);
    auto sequence = Napi::Array::New(env, out.count), rows = Napi::Array::New(env, input.n);
    double sum = 0;
    for (int i = 0; i < out.count; i++) sequence.Set(i, out.order[i]);
    for (int i = 0; i < input.n; i++) {
        auto row = Napi::Object::New(env);
        row.Set("id", i); row.Set("arrival", input.at[i]); row.Set("burst", input.bt[i]);
        row.Set("waiting", out.wt[i]); row.Set("turnaround", out.tat[i]);
        if (input.nonPreemptive[i]) row.Set("nonPreemptive", true);
        rows.Set(i, row); sum += out.wt[i];
    }
    int first = input.bt[out.order[0]];
    result.Set("firstTurn", input.algorithm == 2 && !input.nonPreemptive[out.order[0]] ? turn_size(first, input.quantum) : first);
    result.Set("order", sequence); result.Set("jobs", rows); result.Set("averageWT", sum / input.n);
    return result;
}
static DeadlockInput read_deadlock(const Napi::CallbackInfo &info) {
    auto env = info.Env();
    if (info.Length() != 3 || !info[0].IsArray() || !info[1].IsArray() || !info[2].IsArray())
        throw Napi::TypeError::New(env, "Expected alloc, request, total arrays");
    DeadlockInput input;
    auto alloc = info[0].As<Napi::Array>(), req = info[1].As<Napi::Array>();
    auto total = info[2].As<Napi::Array>(); input.n = alloc.Length(); input.m = total.Length();
    if (input.n < 1 || input.n > MAX_JOBS || input.m < 1 || input.m > MAX_RES || req.Length() != (unsigned)input.n)
        throw Napi::RangeError::New(env, "Invalid matrix dimensions");
    for (int j = 0; j < input.m; j++) input.total[j] = integer(env, total.Get(j), 0, 1000000);
    for (int i = 0; i < input.n; i++) {
        if (!alloc.Get(i).IsArray() || !req.Get(i).IsArray())
            throw Napi::TypeError::New(env, "Expected matrix rows");
        auto a = alloc.Get(i).As<Napi::Array>(), r = req.Get(i).As<Napi::Array>();
        if (a.Length() != (unsigned)input.m || r.Length() != (unsigned)input.m)
            throw Napi::RangeError::New(env, "Invalid row width");
        for (int j = 0; j < input.m; j++) {
            input.alloc[i][j] = integer(env, a.Get(j), 0, 1000000);
            input.request[i][j] = integer(env, r.Get(j), 0, 1000000);
        }
    }
    return input;
}
static Napi::Object deadlock_result(Napi::Env env, const DeadlockInput &input) {
    auto result = Napi::Object::New(env); auto list = Napi::Array::New(env, input.count);
    for (int i = 0; i < input.count; i++) list.Set(i, input.dead[i]);
    result.Set("deadlocked", list);
    result.Set("message", input.count ? "Deadlock detected" : "No Deadlock possible");
    return result;
}
class Work : public Napi::AsyncWorker {
public:
    Napi::Promise::Deferred promise;
    Napi::Reference<Napi::Buffer<unsigned char>> buffer;
    unsigned char *data = nullptr; size_t len = 0;
    Counts counts = {}; std::string kind;
    int unsafe = 0, safe = 0, maximum = 0;
    ScheduleInput scheduleInput;
    ScheduleOutput *scheduleOutput = nullptr;
    DeadlockInput *deadlockInput = nullptr;
    Work(Napi::Env env, std::string name): Napi::AsyncWorker(env),
        promise(Napi::Promise::Deferred::New(env)), kind(name) {}
    ~Work() { free_counts(&counts); delete scheduleOutput; delete deadlockInput; }
    void Execute() override {
        if (kind == "text") {
            if (analyze(data, len, &counts)) SetError("C text analysis failed or distinct-word limit exceeded");
        } else if (kind == "mutex") mutex_demo(&unsafe, &safe);
        else if (kind == "semaphore") {
            maximum = semaphore_demo(); if (maximum < 0) SetError("Semaphore demo failed");
        } else if (kind == "schedule") {
            if (run_schedule(scheduleInput, *scheduleOutput)) SetError("Schedule capacity exceeded");
        } else {
            auto &input = *deadlockInput;
            input.count = detect(input.n, input.m, input.alloc, input.request, input.total, input.dead);
            if (input.count < 0) SetError("Allocations exceed total resources");
        }
    }
    void OnOK() override {
        auto env = Env();
        if (kind == "semaphore") { promise.Resolve(Napi::Number::New(env, maximum)); return; }
        if (kind == "schedule") { promise.Resolve(schedule_result(env, scheduleInput, *scheduleOutput)); return; }
        if (kind == "deadlock") { promise.Resolve(deadlock_result(env, *deadlockInput)); return; }
        auto result = Napi::Object::New(env);
        if (kind == "mutex") { result.Set("unsafe", unsafe); result.Set("safe", safe); }
        else {
            result.Set("words", Napi::Number::New(env, counts.words));
            result.Set("chars", Napi::Number::New(env, counts.chars));
            result.Set("sentences", Napi::Number::New(env, counts.sentences));
            result.Set("paragraphs", Napi::Number::New(env, counts.paragraphs));
            auto words = Napi::Array::New(env, counts.n);
            for (int i = 0; i < counts.n; i++) {
                auto item = Napi::Object::New(env); item.Set("word", counts.top[i].word);
                item.Set("count", Napi::Number::New(env, counts.top[i].count)); words.Set(i, item);
            }
            result.Set("topWords", words);
        }
        promise.Resolve(result);
    }
    void OnError(const Napi::Error &error) override { promise.Reject(error.Value()); }
};
static Napi::Value Analyze(const Napi::CallbackInfo &info) {
    auto env = info.Env();
    if (info.Length() != 1 || !info[0].IsBuffer()) throw Napi::TypeError::New(env, "Expected one Buffer");
    auto b = info[0].As<Napi::Buffer<unsigned char>>(); void *ptr; size_t len;
    if (napi_get_buffer_info(env, b, &ptr, &len) != napi_ok) throw Napi::Error::New(env, "Buffer access failed");
    auto work = new Work(env, "text"); work->buffer = Napi::Persistent(b);
    work->data = static_cast<unsigned char*>(ptr); work->len = len;
    work->Queue(); return work->promise.Promise();
}
static Napi::Value Mutex(const Napi::CallbackInfo &info) {
    auto work = new Work(info.Env(), "mutex"); work->Queue(); return work->promise.Promise();
}
static Napi::Value Semaphore(const Napi::CallbackInfo &info) {
    auto work = new Work(info.Env(), "semaphore"); work->Queue(); return work->promise.Promise();
}
/* Synchronous helpers preserve the existing lab/test API; the server uses .async. */
static Napi::Value Schedule(const Napi::CallbackInfo &info) {
    auto input = read_schedule(info); ScheduleOutput out;
    if (run_schedule(input, out)) throw Napi::Error::New(info.Env(), "Schedule capacity exceeded");
    return schedule_result(info.Env(), input, out);
}
static Napi::Value ScheduleAsync(const Napi::CallbackInfo &info) {
    auto input = read_schedule(info);
    auto work = new Work(info.Env(), "schedule"); work->scheduleInput = input;
    work->scheduleOutput = new ScheduleOutput;
    work->Queue(); return work->promise.Promise();
}
static Napi::Value Deadlock(const Napi::CallbackInfo &info) {
    auto input = read_deadlock(info);
    input.count = detect(input.n, input.m, input.alloc, input.request, input.total, input.dead);
    if (input.count < 0) throw Napi::RangeError::New(info.Env(), "Allocations exceed total resources");
    return deadlock_result(info.Env(), input);
}
static Napi::Value DeadlockAsync(const Napi::CallbackInfo &info) {
    auto input = read_deadlock(info);
    auto work = new Work(info.Env(), "deadlock"); work->deadlockInput = new DeadlockInput(input);
    work->Queue(); return work->promise.Promise();
}
static Napi::Object Init(Napi::Env env, Napi::Object exports) {
    exports.Set("analyzeChunk", Napi::Function::New(env, Analyze));
    exports.Set("mutexDemo", Napi::Function::New(env, Mutex));
    exports.Set("semaphoreDemo", Napi::Function::New(env, Semaphore));
    auto schedule = Napi::Function::New(env, Schedule);
    schedule.Set("async", Napi::Function::New(env, ScheduleAsync)); exports.Set("schedule", schedule);
    auto deadlock = Napi::Function::New(env, Deadlock);
    deadlock.Set("async", Napi::Function::New(env, DeadlockAsync)); exports.Set("detectDeadlock", deadlock);
    return exports;
}
NODE_API_MODULE(os_core, Init)
