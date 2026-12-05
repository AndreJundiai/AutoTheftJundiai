# Compila a biblioteca nativa para Android (arm64-v8a e x86_64) em Release, com CMake + Ninja + NDK.
# Uso (na raiz do projeto): powershell -ExecutionPolicy Bypass -File <skill>/scripts/build_android.ps1 [-Abis arm64-v8a,x86_64] [-Api 24] [-Stl c++_static]
param(
  [string[]]$Abis = @("arm64-v8a", "x86_64"),
  [int]$Api = 24,
  [string]$Stl = "c++_static",
  [string]$Source = "."
)
$ErrorActionPreference = "Stop"

# NDK: ANDROID_NDK_HOME, senão a versão mais nova em %LOCALAPPDATA%\Android\Sdk\ndk
$ndk = $env:ANDROID_NDK_HOME
if (-not $ndk) {
  $base = Join-Path $env:LOCALAPPDATA "Android\Sdk\ndk"
  if (Test-Path $base) { $ndk = (Get-ChildItem $base -Directory | Sort-Object Name -Descending | Select-Object -First 1).FullName }
}
if (-not $ndk -or -not (Test-Path "$ndk\build\cmake\android.toolchain.cmake")) { throw "Android NDK não encontrado (defina ANDROID_NDK_HOME)." }
foreach ($t in "cmake", "ninja") { if (-not (Get-Command $t -ErrorAction SilentlyContinue)) { throw "$t não está no PATH." } }
Write-Host "NDK: $ndk"

foreach ($abi in $Abis) {
  $out = "build/android/$abi"
  cmake -S $Source -B $out -G Ninja -DCMAKE_BUILD_TYPE=Release `
    "-DCMAKE_TOOLCHAIN_FILE=$ndk/build/cmake/android.toolchain.cmake" `
    "-DANDROID_ABI=$abi" "-DANDROID_PLATFORM=android-$Api" "-DANDROID_STL=$Stl"
  if ($LASTEXITCODE) { throw "cmake (configurar $abi) falhou" }
  cmake --build $out --config Release
  if ($LASTEXITCODE) { throw "cmake (compilar $abi) falhou" }
  Get-ChildItem "$out" -Filter *.so -Recurse | Where-Object { $_.DirectoryName -notmatch "_deps" } |
    ForEach-Object { "{0}  {1:N0} KB" -f $_.FullName, ($_.Length / 1KB) }
}
