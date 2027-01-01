#include "main.h"
#include "platform.h"

ADC_HandleTypeDef floor_adc;
SPI_HandleTypeDef card_spi;

HAL_StatusTypeDef floor_input_init(void)
{
    __HAL_RCC_ADC_CLK_ENABLE();
    GPIO_InitTypeDef mark = {.Pin=GPIO_PIN_8,.Mode=GPIO_MODE_OUTPUT_PP};
    HAL_GPIO_Init(GPIOA, &mark);
    GPIO_InitTypeDef pot = {.Pin=GPIO_PIN_0, .Mode=GPIO_MODE_ANALOG};
    HAL_GPIO_Init(GPIOA, &pot);
    GPIO_InitTypeDef key = {.Pin=GPIO_PIN_1, .Mode=GPIO_MODE_INPUT, .Pull=GPIO_PULLUP};
    HAL_GPIO_Init(GPIOA, &key);
    floor_adc.Instance = ADC1;
    floor_adc.Init = (ADC_InitTypeDef){
        .ClockPrescaler=ADC_CLOCK_SYNC_PCLK_DIV4, .Resolution=ADC_RESOLUTION_12B,
        .ScanConvMode=ADC_SCAN_SEQ_FIXED, .NbrOfConversion=1,
        .EOCSelection=ADC_EOC_SINGLE_CONV, .ExternalTrigConv=ADC_SOFTWARE_START,
        .SamplingTimeCommon1=ADC_SAMPLETIME_39CYCLES_5,
        .SamplingTimeCommon2=ADC_SAMPLETIME_39CYCLES_5
    };
    ADC_ChannelConfTypeDef input = {.Channel=ADC_CHANNEL_0,
        .Rank=ADC_RANK_CHANNEL_NUMBER, .SamplingTime=ADC_SAMPLINGTIME_COMMON_1};
    HAL_StatusTypeDef rc = HAL_ADC_Init(&floor_adc);
    return rc == HAL_OK ? HAL_ADC_ConfigChannel(&floor_adc, &input) : rc;
}

HAL_StatusTypeDef journal_port_init(void)
{
    __HAL_RCC_SPI1_CLK_ENABLE();
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);
    GPIO_InitTypeDef select = {.Pin=GPIO_PIN_6,.Mode=GPIO_MODE_OUTPUT_PP};
    HAL_GPIO_Init(GPIOB, &select);
    GPIO_InitTypeDef bus = {.Pin=GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5,
        .Mode=GPIO_MODE_AF_PP,.Alternate=GPIO_AF0_SPI1,
        .Speed=GPIO_SPEED_FREQ_HIGH, .Pull=GPIO_PULLUP};
    HAL_GPIO_Init(GPIOB, &bus);
    card_spi.Instance = SPI1;
    card_spi.Init = (SPI_InitTypeDef){
        .Mode=SPI_MODE_MASTER,.Direction=SPI_DIRECTION_2LINES,.DataSize=SPI_DATASIZE_8BIT,
        .CLKPolarity=SPI_POLARITY_LOW,.CLKPhase=SPI_PHASE_1EDGE,
        .NSS=SPI_NSS_SOFT,.BaudRatePrescaler=SPI_BAUDRATEPRESCALER_128,
        .FirstBit=SPI_FIRSTBIT_MSB,.CRCPolynomial=7
    };
    return HAL_SPI_Init(&card_spi);
}

static int result(HAL_StatusTypeDef rc)
{
    if (rc==HAL_OK) return OK;
    return (HAL_I2C_GetError(&hi2c1)&HAL_I2C_ERROR_AF) ? NACK : TIMEOUT;
}
static int transfer(uint8_t addr,uint8_t reg,uint8_t *v)
{
    uint32_t start=HAL_GetTick();
    I2C1->ICR=I2C_ICR_STOPCF|I2C_ICR_NACKCF;
    I2C1->CR2=(addr<<1)|((v?2UL:1UL)<<16)|I2C_CR2_AUTOEND|I2C_CR2_START;
    unsigned phase=0;
    uint32_t sent=0;
    for (;;) {
        uint32_t f=I2C1->ISR;
        if (f&I2C_ISR_NACKF) {
            I2C1->CR2|=I2C_CR2_STOP;
            I2C1->ICR=I2C_ICR_NACKCF|I2C_ICR_STOPCF;
            return NACK;
        }
        if (phase==0 && (f&I2C_ISR_TXIS)) {
            I2C1->TXDR=reg;
            sent=SysTick->VAL;
            phase=1;
        } else if (phase==1 && v) {
            // Model-specific pacing: 9 clocks at 100 kHz plus 30 us guard.
            uint32_t dt=sent-SysTick->VAL;
            if (dt>sent) dt+=SysTick->LOAD+1;
            if (dt>=5760) {
                I2C1->TXDR=*v;
                phase=2;
            }
        } else if (phase && (f&I2C_ISR_STOPF)) {
            I2C1->ICR=I2C_ICR_STOPCF;
            return OK;
        }
        if (HAL_GetTick()-start>=5) {
            HAL_I2C_DeInit(&hi2c1);
            HAL_I2C_Init(&hi2c1);
            return TIMEOUT;
        }
    }
}
static int fetch(uint8_t addr,uint8_t reg,uint8_t *p,unsigned n)
{
    int rc=transfer(addr,reg,NULL);
    if (!rc) rc=result(HAL_I2C_Master_Receive(&hi2c1,addr<<1,p,n,6));
    return rc;
}
static int set(uint8_t addr,uint8_t reg,uint8_t v)
{
    return transfer(addr,reg,&v);
}
static void cs(bool active)
{
    HAL_GPIO_WritePin(GPIOB,GPIO_PIN_6,active?GPIO_PIN_RESET:GPIO_PIN_SET);
}
static uint8_t octet(uint8_t tx)
{
    uint8_t rx=0xff;
    if (HAL_SPI_TransmitReceive(&card_spi,&tx,&rx,1,3)!=HAL_OK) return 0xff;
    return rx;
}
const RegisterBus i2c_port={fetch,set};
const CardBus spi_port={cs,octet,HAL_GetTick};
int sample_floor(uint16_t *value)
{
    HAL_GPIO_WritePin(GPIOA,GPIO_PIN_8,GPIO_PIN_SET);
    int r=HAL_ADC_Start(&floor_adc);
    if (!r) r=HAL_ADC_PollForConversion(&floor_adc,2);
    if (!r) *value=HAL_ADC_GetValue(&floor_adc);
    HAL_ADC_Stop(&floor_adc);
    HAL_GPIO_WritePin(GPIOA,GPIO_PIN_8,GPIO_PIN_RESET);
    return r ? TIMEOUT : OK;
}
bool reference_down(void)
{
    return HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_1)==GPIO_PIN_RESET;
}
