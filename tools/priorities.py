"""Make a separate scheduler capture build from an unmodified release."""
from pathlib import Path
import json,sys,subprocess as sp
root=Path(sys.argv[1]).resolve()
root.mkdir()
archive=sp.check_output(['git','archive',sys.argv[2],'firmware','diagram.json','wokwi.toml'])
sp.run(['tar','xf','-','-C',str(root)],input=archive,check=True)
def change(path,source,destination):
    path=root/'firmware/Platform'/path
    text=path.read_text()
    assert text.count(source)==1
    path.write_text(text.replace(source,destination))
change('scope.c','    HAL_GPIO_Init(GPIOA,&outputs);','''    outputs.Pin|=GPIO_PIN_6|GPIO_PIN_7|GPIO_PIN_12;
    HAL_GPIO_Init(GPIOA,&outputs);''')
change('scope.c','#include "scope.h"','''#include "scope.h"
void priority_pins(unsigned p)
{
    unsigned mask=GPIO_PIN_6|GPIO_PIN_7|GPIO_PIN_12;
    unsigned code=((p&3u)<<6)|((p&4u)<<10);
    GPIOA->BSRR=((mask^code)<<16)|code;
}''')
config=root/'firmware/Platform/FreeRTOSConfig.h'
line=next(s for s in config.read_text().splitlines() if s.startswith('#define traceTASK_SWITCHED_IN()'))
original=line.split('()',1)[-1].strip()
change(config.name,line,'void priority_pins(unsigned);\n#define traceTASK_SWITCHED_IN() do { '
       +original+';priority_pins(pxCurrentTCB->uxPriority); } while(0)')
file=root/'diagram.json'
d=json.loads(file.read_text())
part=next(p for p in d['parts'] if p['id']=='trace')
part['attrs']['channelNames']='STORE,REQUEST,ACCEPT,IMU,ADC,P0,P1,P2'
for pair in d['connections']:
    if pair[0] in ('trace:D5','trace:D6','trace:D7'):
        pair[1]='nucleo:PA'+str([6,7,12][int(pair[0][-1])-5])
file.write_text(json.dumps(d,indent=2,ensure_ascii=False)+'\n')
