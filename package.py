from pathlib import Path
import subprocess as sp,sys,os
root=Path(os.getenv("PLATFORMIO_CORE_DIR",Path.home()/".platformio"))/"packages"
fw=root/"framework-arduinoespressif8266"
t=root/"toolchain-xtensa/bin"
e=fw/"bootloaders/eboot"
d=Path(".pio/build/esp").resolve()
prefix=(e/"eboot.c").read_text().split("uint8_t read_flash_byte")[0].replace("#include <uzlib.h>","")
(d/"loader.c").write_text(prefix+Path("boot.c").read_text())
sp.run([t/"xtensa-lx106-elf-gcc","-Os","-mlongcalls","-nostdlib","-ffunction-sections","-fdata-sections","-Wl,--gc-sections","-umain","-Teboot.ld","-I",Path.cwd(),"-I",e,"-I",fw/"tools/sdk/include",d/"loader.c","-o",d/"loader.elf"],cwd=e,check=True)
sp.run([sys.executable,fw/"tools/elf2bin.py","-e",d/"loader.elf","-a",d/"firmware.elf","-m","dio","-f","40","-s","4M","-p",t,"-o",d/"controller.bin"],check=True)
raw=(d/"controller.bin").read_bytes()
assert raw[4096]==233 and raw[:4]==(d/"firmware.bin").read_bytes()[:4]
if Path('loader.bin').exists() and '--new-loader' not in sys.argv:assert raw[:4096]==Path('loader.bin').read_bytes()
else:Path('loader.bin').write_bytes(raw[:4096])

