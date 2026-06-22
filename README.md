# NativeNtRuntimeClean

This is a small Visual Studio C++ console project that isolates a private Nt-call runtime.

The project keeps headers and source files in the same folder and uses namespace-based functions instead of classes.

## File Layout

- `PrivateNtApi.h/.cpp`: public call layer. Other projects should include this header.
- `PrivateNtRuntime.h/.cpp`: process-wide runtime state, Nt routine table, initialization, shutdown.
- `NtStubBuilder.h/.cpp`: architecture-specific private Nt stub generation.
- `MemoryUtils.h/.cpp`: raw memory helpers and executable memory allocation.
- `NtTypes.h`: Nt status values, structures, routine ids, and function pointer types.
- `Main.cpp`: console self-test only.

## Build

Open `NativeNtRuntimeClean.sln` with Visual Studio 2022, or build with MSBuild:

```powershell
MSBuild.exe .\NativeNtRuntimeClean.sln /p:Configuration=Debug /p:Platform=x64 /m
MSBuild.exe .\NativeNtRuntimeClean.sln /p:Configuration=Debug /p:Platform=x86 /m
```
