# Compila os kernels do Cycles (kernel.cu: bake e render; filter.cu: denoise do render) para placas AMD com o HIP SDK.
# Leva uns 3 minutos.
# Uso: powershell -File tools/debug/hip/compilar_kernel_hip.ps1 [-Arch gfx1031] [-Saida <pasta>]
# Os arquivos kernel_<arch>.hipfb e filter_<arch>.hipfb vao em 2.79/scripts/addons/cycles/lib/ ao lado do executavel (compilado com WITH_CYCLES_DEVICE_HIP=ON).
param([string]$Arch = "gfx1031", [string]$Saida = ".")
$raiz = (Resolve-Path "$PSScriptRoot\..\..\..").Path -replace '\\', '/'
$sdk = $env:HIP_PATH
if (-not $sdk) { $sdk = "C:\Program Files\AMD\ROCm\7.2" }
# O <cmath> do MSVC 14.5x conflita com o clang do HIP: usa os headers do 14.16 (toolset v141).
$msvc = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\VC\Tools\MSVC\14.16.*\include" -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $msvc) { Write-Output "Falta o toolset MSVC v141 (14.16)"; exit 1 }
foreach ($nome in "filter", "kernel") {
$destino = Join-Path $Saida "${nome}_$Arch.hipfb"
& (Join-Path $sdk "bin\hipcc.exe") -x hip "--offload-arch=$Arch" --offload-device-only -O2 -ffast-math -std=c++14 -w `
    -isystem $msvc.FullName -I "$raiz/source/intern/cycles" -I "$raiz/source/intern/cycles/kernel/kernels/cuda" -DNVCC `
    -c "$PSScriptRoot\${nome}_hip.cu" -o $destino
if ($LASTEXITCODE -ne 0) { Write-Output "Falhou ($LASTEXITCODE)"; exit 1 }
Write-Output "Gravado $destino"
}
