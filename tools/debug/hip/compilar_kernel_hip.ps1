$c="C:\Program Files\AMD\ROCm\7.2\bin\hipcc.exe"; $old="C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC\14.16.27023\include"
& $c -x hip --offload-arch=gfx1031 --offload-device-only -O2 -ffast-math -std=c++14 -isystem $old -I D:/AnastacioEngine/source/intern/cycles -I D:/AnastacioEngine/source/intern/cycles/kernel/kernels/cuda -DNVCC -c ks.cu -o ks.hipfb 2> err.txt
"exit $LASTEXITCODE"; (Select-String -Path err.txt -Pattern "error:" | measure).Count; Select-String -Path err.txt -Pattern "error:" | select -First 14 | % Line
