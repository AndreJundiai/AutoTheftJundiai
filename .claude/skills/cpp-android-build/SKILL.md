---
name: cpp-android-build
description: Configura e executa compilação cruzada (cross-compilation) de código C++ para Android (.so) com qualidade de produção, LTO, ocultação de símbolos e otimizações equivalentes ao Windows Release (/O2). Use quando o usuário pedir para compilar C++ para Android, gerar bibliotecas .so via NDK ou configurar CMake multiplataforma Windows/Android.
---

# Compilação C++ para Android (Padrão Produção Windows)

Esta skill instrui como configurar e compilar bibliotecas nativas C++ para Android (`arm64-v8a` e `x86_64`) usando CMake, Ninja e Android NDK, replicando a performance, limpeza de símbolos e otimização de um build Release no Windows.

> **Neste repositório** a versão C++ fica em `cpp/`, gera uma única `libatj.so` (NativeActivity do raylib) e o APK é
> compilado e empacotado pelo CI (`.github/workflows/cpp.yml` → `cpp/android/empacotar.sh`). As regras abaixo já
> estão aplicadas no bloco `if(ANDROID)` de `cpp/CMakeLists.txt`; o template serve para projetos novos.

## Pré-requisitos do Ambiente
Antes de iniciar o build, verifique se o ambiente possui:
1. **Android NDK (r26+)**: Definido na variável de ambiente `ANDROID_NDK_HOME` (no CI: `ANDROID_NDK_LATEST_HOME`) ou instalado em `%LOCALAPPDATA%\Android\Sdk\ndk\` (Windows) / `~/Android/Sdk/ndk/` (Linux).
2. **CMake (3.22+)** e **Ninja** disponíveis no `PATH` do sistema.

## Passo a Passo de Execução

### 1. Adequação de Visibilidade de Símbolos (C++)
No Windows, símbolos de DLLs são ocultos por padrão (exigindo `__declspec(dllexport)`). No Clang/Android, tudo é exportado por padrão. Para manter a mesma qualidade e segurança, garanta que funções públicas usem a macro de exportação abaixo:

```cpp
#if defined(_WIN32)
    #define API_EXPORT __declspec(dllexport)
#else
    #define API_EXPORT __attribute__((visibility("default")))
#endif
```

Numa NativeActivity, o único símbolo que o Android procura é `ANativeActivity_onCreate` (já marcado `JNIEXPORT` no
`android_native_app_glue` e mantido com `-u ANativeActivity_onCreate`); funções chamadas por JNI (`Java_...`) precisam de `API_EXPORT`/`JNIEXPORT`.

### 2. Configuração do `CMakeLists.txt`
Se o projeto ainda não possuir um `CMakeLists.txt` otimizado para cross-compilation, utilize o template disponível em `templates/CMakeLists.txt` desta skill. Ele aplica automaticamente:
- **LTO (Link-Time Optimization)** em modo Release.
- **`-O3 -fvisibility=hidden -ffunction-sections -fdata-sections`** no Android.
- **`-Wl,--gc-sections -Wl,--strip-all`** no linker do Android para remover código morto e tabelas de debug.

### 3. Execução do Build
Execute o script na raiz do projeto alvo (ou invoque o CMake diretamente):

```powershell
powershell -ExecutionPolicy Bypass -File "<caminho-da-skill>/scripts/build_android.ps1"
```

```bash
bash "<caminho-da-skill>/scripts/build_android.sh"   # Linux/macOS/CI
```

### 4. Validação da Saída
Após o término, confirme se os binários foram gerados com sucesso e possuem tamanho otimizado (stripped):
- `build/android/arm64-v8a/lib<nome>.so` (Dispositivos físicos modernos)
- `build/android/x86_64/lib<nome>.so` (Emuladores)

Verifique com `llvm-readelf --dyn-syms lib<nome>.so | wc -l` (poucos símbolos exportados) e `llvm-readelf -S` (sem seções `.debug_*` nem `.symtab`).

## Regras de Qualidade
- **STL:** Utilize sempre `-DANDROID_STL=c++_shared` se houver mais de uma biblioteca `.so` no projeto para evitar duplicação de runtime e falhas em exceções/RTTI. Com uma só `.so` (caso deste jogo), `c++_static` (o padrão) é o correto.
- **Target API:** Utilize no mínimo `android-24` (Android 7.0), garantindo suporte nativo a recursos modernos de 64 bits.
- **Arquiteturas:** Evite compilar para `armeabi-v7a` (32 bits), a menos que o usuário exija explicitamente suporte legado.
