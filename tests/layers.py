from pathlib import Path
import re
for layer in ("App","Devices"):
    for src in (Path("firmware")/layer).glob("*.[ch]"):
        for header in re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)',src.read_text(),re.M):
            if header in ('stdint.h','stdbool.h','stdlib.h','stddef.h','string.h','limits.h','stdio.h'): continue
            if '/' in header or not (src.parent/header).is_file():
                raise SystemExit(f"{src} directly includes {header}")
print("Layers OK: App and Devices use only local and standard headers")
