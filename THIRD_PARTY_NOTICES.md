# Third-party software

## Reflux Importer
Reflux Importer is built on these libraries (NuGet packages; licences as stated by each package):

| Library | Licence | Project |
| --- | --- | --- |
| CUE4Parse | Apache-2.0 | https://github.com/FabianFG/CUE4Parse |
| Serilog, Serilog.Sinks.Console | Apache-2.0 | https://serilog.net |
| Newtonsoft.Json | MIT | https://www.newtonsoft.com/json |
| Blake3 | BSD-2-Clause | https://github.com/xoofx/Blake3.NET |
| BouncyCastle.Cryptography | MIT | https://www.bouncycastle.org |
| Berrysoft.XXTea | MIT | https://github.com/Berrysoft/Berrysoft.XXTea |
| CommunityToolkit.HighPerformance | MIT | https://github.com/CommunityToolkit/dotnet |
| FixedMathSharp | MIT | https://github.com/mrdav30/FixedMathSharp |
| Fmod5Sharp | MIT | https://github.com/SamboyCoding/Fmod5Sharp |
| GenericReader | MIT | https://www.nuget.org/packages/GenericReader |
| IndexRange | MIT | https://github.com/bgrainger/IndexRange |
| Infrablack.UE4Config | MIT | https://github.com/Wortex17/UE4Config |
| K4os.Compression.LZ4, K4os.Compression.LZ4.Streams, K4os.Hash.xxHash | MIT | https://github.com/MiloszKrajewski |
| LZMA-SDK | MIT | https://github.com/monemihir/LZMA-SDK |
| MemoryPack, MemoryPack.Core | MIT | https://github.com/Cysharp/MemoryPack |
| Microsoft.Bcl.Memory, System.IO.Hashing, System.Numerics.Tensors | MIT | https://dot.net |
| NAudio.Core | MIT | https://github.com/naudio/NAudio |
| OffiUtils | MIT | https://www.nuget.org/packages/OffiUtils |
| OggVorbisEncoder | MIT | https://github.com/SteveLillis/.NET-Ogg-Vorbis-Encoder |
| Oodle.NET, OodleSharp | MIT | https://www.nuget.org/packages/Oodle.NET |
| SubstreamSharp | MIT | https://www.nuget.org/packages/SubstreamSharp |
| VGAudio | MIT | https://github.com/Thealexbarney/VGAudio |
| Zlib-ng.NET | MIT | https://www.nuget.org/packages/Zlib-ng.NET |
| ZstdSharp.Port | MIT | https://github.com/oleg-st/ZstdSharp |

Included as source in `native/astcenc` and as built libraries in the importer's download: **astc-encoder** by Arm Limited
(Apache-2.0, `native/astcenc/LICENSE.txt`), https://github.com/ARM-software/astc-encoder: compresses pictures for phones'
graphics chips.

Optional, not included: **ISPC Texture Compressor** by Intel (MIT), https://github.com/GameTechDev/ISPCTextureCompressor,
used only if its library is placed next to the importer (re-encoded Mac pictures as BC7; phone pictures if ARM's is missing).

Films the importer draws are encoded by the operating system's own encoder (macOS `avconvert`, Windows Media Foundation,
Android's media codecs).

## Reflux Player
Reflux Player uses the Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States
of America and elsewhere. Unreal® Engine, Copyright 1998–2026, Epic Games, Inc. All rights reserved.

The project in `Player/` needs the Unreal Engine, which is not included and has its own licence (https://www.unrealengine.com/eula). `Player/Source/DrunkenGoddess/Lua`
contains Lua's source with its licence.

The app includes the engine's own third-party components (the Mac app carries their notices as `NOTICES.txt` inside the app
bundle), among them the
**Roboto** font (Apache-2.0) and the **Bink Audio** decoder. The Android app also includes Google's Android Games SDK
quality library (`libvkquality`, Apache-2.0).

Reflux Player also carries Reflux Importer, so it can make its pack itself: compiled ahead of time with **.NET**
(the .NET runtime and libraries, MIT, https://github.com/dotnet/runtime) together with the libraries listed above and
ARM's **astc-encoder** (Apache-2.0).

The test menu's script runner contains **Lua 5.4** (https://www.lua.org), MIT licence:

> Copyright (C) 1994-2026 Lua.org, PUC-Rio.
>
> Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
> documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
> rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit
> persons to whom the Software is furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
> Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
> WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
> COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
> OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
