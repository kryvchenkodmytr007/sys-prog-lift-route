#include "main.h"
#include "scope.h"
#include "archive.h"
#include "meters.h"
#include "levels.h"
#include "source.h"
#include "dispatch.h"
#include <string.h>

extern bool hold_clock;
static Barometer bar={.bus=&i2c_port,.address=0x77};
static Inertial imu={.bus=&i2c_port,.address=0x68};
static Air air;
static Motion axes;
static Levels levels;
static Route route;
static int b,m,a,s,motion,height;
static volatile bool print_beat;
static QueueHandle_t commits;
static StaticQueue_t descriptor;
static uint8_t pending[3*sizeof(Leg)];
static unsigned air_time,phase,ready,next[NJOBS],origin,scenario,work,errors,writes,seed;
static const char *const states[]={"REFERENCE","STOPPED","ASCEND","DESCEND","SETTLING","LOST"};
static unsigned interval(void) { return scenario==2?30000:4300; }
static unsigned elapsed(void) { return HAL_GetTick()-origin; }
static void begin(unsigned mode)
{
    if (kernel_active) { stats_reset();taskENTER_CRITICAL(); }
    scenario=mode;
    origin=HAL_GetTick();
    seed=27;
    errors=writes=work=lost=ore=0;
    memset(timing,0,sizeof timing);
    for (int j=0;j<NJOBS;++j) next[j]=origin+10;
    phase=air_time=0;
    levels.zero=levels.pa=0;
    reference(&route);
    if (kernel_active) taskEXIT_CRITICAL();
    say("BEGIN S%u source=%s tick=%u",mode,SOURCE,origin);
}
static void status(void)
{
    say("S%u t=%u %s Pa=%d h=%d mm Z=%d motion=%d pitch=%d ref=%u err=%d/%d/%d/%d",scenario,elapsed(),states[route.mode],air.pa,height,axes.mg[2],motion,levels.pitch,route.ref,b,m,a,s);
}
static void summary(void)
{
    say("TOTAL S%u t=%u busy_us=%u stack=%u heap=0 errors=%u writes=%u lost=%u ore=%u id=%u",scenario,elapsed(),busy_time(),depth(),errors,writes,lost,ore,route.seq);
}
static void command(char *cmd,unsigned received)
{
    unsigned wait=stamp()-received;
    record(&timing[COMMAND].runtime,wait);
    if (cmd[0]=='S' && cmd[1]>='1' && cmd[1]<='3' && !cmd[2]) begin(cmd[1]-'0');
    else if (!strcmp(cmd,"LIVE")) begin(0);
    else if (!strcmp(cmd,"LOG")) export_log();
    else if (!strcmp(cmd,"STATUS")) status();
    else if (!strcmp(cmd,"STATS")) {
        summary();trace_report();task_report();say("END %s",SOURCE);
    } else if (!strcmp(cmd,"TASKS")) task_report();
    else if (!strcmp(cmd,"STACK")) summary();
    else if (!strcmp(cmd,"PING")) say("PONG us=%u",wait);
    else {
        if (!strcmp(cmd,"FAIL")) bar.address=0x76;
        else if (!strcmp(cmd,"IMUFAIL")) imu.address=0x69;
        else if (!strcmp(cmd,"TIMEOUT")) hold_clock=true;
        else if (!strcmp(cmd,"RECOVER")) {
            hold_clock=false;bar.address=0x77;imu.address=0x68;
        } else { say("UNKNOWN");return; }
        say("BUS %s t=%u",cmd,elapsed());
    }
}
static void input(void)
{
    uint16_t code;
    a=sample_floor(&code);
    if (!a && controls(&levels,code,request||reference_down())) {
        reference(&route);
        unsigned latency=0;
        if (request) {
            GPIOA->BSRR=GPIO_PIN_4;
            latency=stamp()-request_at;
            record(&timing[RESPONSE].runtime,latency);
            request=false;
            GPIOA->BRR=GPIO_PIN_10|GPIO_PIN_4;
        }
        say("REF %u p0=%d delay_us=%u",route.ref,levels.zero,latency);
    }
}
static void inertia(void)
{
    GPIOB->BSRR=GPIO_PIN_0;
    int old=m;
    if (m) m=imu_open(&imu);
    if (!m) m=imu_read(&imu,&axes);
    GPIOB->BRR=GPIO_PIN_0;
    if (old!=m) say("IMU err=%d t=%u",m,elapsed());
    if (m) { errors++;taskENTER_CRITICAL();unavailable(&route);taskEXIT_CRITICAL();return; }
    motion=vibration(axes.mg[2],axes.dps10[2]);
    if (scenario>=2 && elapsed()>=1000 && (elapsed()-1000)%interval()<360) motion=1;
}
static void store(const Leg *leg)
{
    unsigned t=stamp();
    GPIOA->BSRR=GPIO_PIN_9;
    seed=seed*1664525u+1013904223u;
    if (scenario>=2) schedule_probe(2+(seed>>16)%20);
    s=persist(leg);
    GPIOA->BRR=GPIO_PIN_9;
    unsigned duration=stamp()-t;
    record(&timing[COMMIT].runtime,duration);
    if (s) errors++;else writes++;
    say("SD id=%u dh=%d mm h=%d ms=%u write_us=%u rc=%d",leg->seq,leg->delta_mm,leg->end_mm,leg->ms,duration,s);
}
static void process(void)
{
    unsigned start=stamp();
    release_job(PROCESS,start,100000);
    int pa=air.pa;
    if (scenario>=2 && elapsed()>=1000 && ((elapsed()-1000)/interval())%2==0) pa-=72;
    taskENTER_CRITICAL();
    height=smooth_air(&levels,pa);
    Leg leg;
    bool done=!m && !a && observe(&route,HAL_GetTick(),height,levels.pitch,motion,&leg);
    record(&timing[PROCESS].runtime,stamp()-start);
    taskEXIT_CRITICAL();
    if (done && xQueueSend(commits,&leg,0)!=pdTRUE) { errors++;say("FULL SD"); }
}
static bool due(unsigned job,unsigned period,unsigned now)
{
    if ((int32_t)(now-next[job])<0) return false;
    unsigned missed=(now-next[job])/period;
    next[job]+=(missed+1)*period;
    timing[job].miss+=missed;
    release_job(job,stamp(),period*1000);
    return true;
}
static void measure_air(unsigned now)
{
    if (phase ? (int32_t)(now-ready)<0 : !due(AMBIENT,100,now)) return;
    unsigned start=stamp();
    int old=b;
    if (!phase) {
        if (b) b=bar_open(&bar);
        if (!b) b=bar_temperature(&bar);
    } else if (phase==1) b=bar_pressure(&bar);
    else b=bar_finish(&bar,&air);
    air_time+=stamp()-start;
    ready=HAL_GetTick()+8;
    if (b!=old) say("BMP err=%d t=%u",b,elapsed());
    if (b || ++phase==3) {
        phase=0;
        record(&timing[AMBIENT].runtime,air_time);
        air_time=0;
        if (b) { unavailable(&route);errors++; }
        else process();
    }
}
static void beacon(void)
{
    say("T S%u t=%u %s h=%d E=%u SD=%u RX=%u/%u",scenario,elapsed(),states[route.mode],height,errors,writes,lost,ore);
}
static void run(int job,void (*fn)(void))
{
    unsigned start=stamp();
    fn();
    record(&timing[job].runtime,stamp()-start);
}
static void panel(void *arg)
{
    (void)arg;
    TickType_t wake=xTaskGetTickCount();
    for (;;) {
        xTaskDelayUntil(&wake,pdMS_TO_TICKS(10));
        unsigned now=HAL_GetTick();
        if (due(INPUT,10,now)) run(INPUT,input);
        if (due(BEACON,1000,HAL_GetTick())) {
            HAL_GPIO_TogglePin(Led_GPIO_Port,Led_Pin);
            xTaskNotifyGive(terminal);
            print_beat=1;
        }
    }
}
static void sensors(void *arg)
{
    (void)arg;
    TickType_t wake=xTaskGetTickCount();
    for (;;) {
        xTaskDelayUntil(&wake,1);
        if (due(INERTIA,20,HAL_GetTick())) run(INERTIA,inertia);
        measure_air(HAL_GetTick());
    }
}
static void logbook(void *arg)
{
    (void)arg;
    Leg leg;
    for (;;) if (xQueueReceive(commits,&leg,portMAX_DELAY)) store(&leg);
}
static void console(void *arg)
{
    (void)arg;
    stats_reset();
    for (;;) {
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        if (print_beat==1) {
            print_beat=0;
            run(BEACON,beacon);
        }
        char cmd[16];unsigned at;
        while (take(cmd,&at)) {
            unsigned received=stamp();
            command(cmd,at);
            record(&timing[CONSOLE].runtime,stamp()-received);
        }
    }
}
#define SPAWN(entry,words,priority) \
    static StaticTask_t tcb_##entry; \
    static StackType_t stack_##entry[words]; \
    TaskHandle_t h_##entry=xTaskCreateStatic(entry,#entry,words,NULL,priority,stack_##entry,&tcb_##entry); \
    configASSERT(h_##entry)
void run_bench(void)
{
    a=floor_input_init();
    s=journal_port_init();
    route_bus_init();
    scope_init();
    say("BOOT LiftRoute RTOS %s Hz=%u",SOURCE,HAL_RCC_GetSysClockFreq());
    b=bar_open(&bar);m=imu_open(&imu);
    say("SENSORS ms=%u BMP=%d MPU=%d ADC=%d",HAL_GetTick(),b,m,a);
    if (!s) s=restore(&route);
    say("READY ms=%u SD=%d last=%u",HAL_GetTick(),s,route.seq);
    begin(0);
    dispatch_init();
    commits=xQueueCreateStatic(3,sizeof(Leg),pending,&descriptor);
    configASSERT(commits);
    SPAWN(panel,208,4);
    SPAWN(sensors,232,3);
    SPAWN(console,296,2);
    terminal=h_console;
    SPAWN(logbook,208,1);
    run_dispatch();
}
