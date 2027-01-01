#include "main.h"
#include "platform.h"
#include "meters.h"
#include "levels.h"
#include "sector.h"
#include <stdio.h>
#include <string.h>

static Barometer bar={.bus=&i2c_port,.address=0x77};
static Inertial imu={.bus=&i2c_port,.address=0x68};
static Medium sd={.bus=&spi_port};
static uint8_t block[512];
static Air air;
static Motion axes;
static Levels levels;

static int storage_test(void)
{
    int r=mount_card(&sd);
    if (!r) {
        for (int i=0;i<512;i++) block[i]=i^0xa5;
        r=write_sector(&sd,32,block);
    }
    if (!r) {
        memset(block,0,sizeof block);
        r=read_sector(&sd,32,block);
        if (!r) for (int i=0;i<512;i++) if (block[i]!=(uint8_t)(i^0xa5)) return INVALID;
    }
    return r;
}
void run_bench(void)
{
    uint16_t code=0;
    int a=floor_input_init(), s=journal_port_init();
    printf("BOOT LiftRoute L2 SYS=%lu ADC=%d SPI=%d\r\n",HAL_RCC_GetSysClockFreq(),a,s);
    route_bus_init();
    int b=bar_open(&bar), m=imu_open(&imu);
    uint8_t wrong=0;
    int nack=i2c_port.read(0x76,0xd0,&wrong,1);
    printf("TEST BMP=%d ID=%02X MPU=%d ID=%02X absent76=%d\r\n",b,bar.id,m,imu.id,nack);
    if (!s) s=storage_test();
    printf("TEST SD=%d CMD=%u R1=%02X HC=%u LBA=32 bytes=512\r\n",s,sd.last_cmd,sd.response,sd.high_capacity);
    if (!a) a=sample_floor(&code);
    printf("TEST ADC=%d raw=%u REF=%u\r\n",a,code,reference_down());
    uint32_t start=HAL_GetTick(),next=start, due=start, phase=0, count=0;
    int32_t height=0;
    uint8_t mode='A';
    for (;;) {
        uint8_t key;
        if (HAL_UART_Receive(&huart2,&key,1,0)==HAL_OK) {
            if (key=='B'||key=='M'||key=='C'||key=='A') mode=key;
            if (key=='F'||key=='R') {
                bar.address=key=='F'?0x76:0x77;
                b=bar_open(&bar);
                phase=0;
            }
            if (key=='S') s=storage_test();
            if (key>32) printf("CMD %c mode=%c bar=%d sd=%d\r\n",key,mode,b,s);
        }
        uint32_t now=HAL_GetTick();
        if ((int32_t)(now-next)<0) continue;
        next+=10;
        if (mode=='A'||mode=='C') {
            a=sample_floor(&code);
            if (!a && controls(&levels,code,reference_down()))
                printf("REF t=%lu p0=%ld\r\n",now,levels.zero);
        }
        if ((mode=='M'||mode=='A') && count%2==0) {
            if (m) m=imu_open(&imu);
            if (!m) m=imu_read(&imu,&axes);
        }
        if ((mode=='B'||mode=='A') && (int32_t)(now-due)>=0) {
            if (!phase) {
                if (b) b=bar_open(&bar);
                if (!b) b=bar_temperature(&bar);
                phase=1;due=now+10;
            } else if (phase==1) {
                b=bar_pressure(&bar);
                phase=2;due=now+10;
            } else {
                b=bar_finish(&bar,&air);
                if (!b) height=smooth_air(&levels,air.pa);
                phase=0;due=now+80;
            }
            if (b) { phase=0;due=now+200; }
        }
        if (++count%50==0) {
            HAL_GPIO_TogglePin(Led_GPIO_Port,Led_Pin);
            printf("%c t=%lu err=%d/%d/%d/%d Pa=%ld dC=%ld mm=%ld Zmg=%d G10=%d motion=%d adc=%u pitch=%ld ref=%u\r\n",
               mode,now,b,m,a,s,air.pa,air.deci_c,height,axes.mg[2],axes.dps10[2],
               vibration(axes.mg[2],axes.dps10[2]),code,levels.pitch,levels.down);
        }
    }
}
