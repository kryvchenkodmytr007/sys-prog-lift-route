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

static void cs(bool active)
{
    HAL_GPIO_WritePin(GPIOB,GPIO_PIN_6,active?GPIO_PIN_RESET:GPIO_PIN_SET);
}
static uint8_t octet(uint8_t tx)
{
    uint8_t rx=0xff;
    // A single byte may be preempted by a complete 5 ms IMU poll.
    if (HAL_SPI_TransmitReceive(&card_spi,&tx,&rx,1,30)!=HAL_OK) return 0xff;
    return rx;
}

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
