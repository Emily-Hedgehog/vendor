# 第三方源码与资源

所有库均已放在项目中。下表记录下载时的归档地址和 SHA-256，便于复查版本。摘要对应原始下载文件。项目仅保留构建所需的源码、头文件、构建配置及相关文档，省略部分上游测试、样例和大型资产。

| 组件 | 来源 | SHA-256 |
| --- | --- | --- |
| glfw | [3.4](https://codeload.github.com/glfw/glfw/zip/refs/tags/3.4) | A133DDC3D3C66143EBA9035621DB8E0BCF34DBA1EE9514A9E23E96AFD39FD57A |
| glm | [1.0.3](https://codeload.github.com/g-truc/glm/zip/refs/tags/1.0.3) | 3AA4347B8F13CBA882DF1C7B61A6CA910C75A875C56EC3D75D7DC9AE8EAC34DF |
| glad | [v2.0.8](https://codeload.github.com/Dav1dde/glad/zip/refs/tags/v2.0.8) | 471886D363EA2B7E2F92081266C4775DE91EE971A10359BD33559F1C5A1CBB92 |
| assimp | [v6.0.5](https://codeload.github.com/assimp/assimp/zip/refs/tags/v6.0.5) | 89E477E89DF739ECC7DD21874897AC2E70C8944EB1074FBDBBDBF4DD2DE6A403 |
| JoltPhysics | [v5.6.0](https://codeload.github.com/jrouwe/JoltPhysics/zip/refs/tags/v5.6.0) | 0AF9BEEA51637EF805E624FE838EA2870F7B68CD48CBE1615C853BD9BCF4F1D7 |
| freetype | [VER-2-15-0](https://codeload.github.com/freetype/freetype/zip/refs/tags/VER-2-15-0) | 603A6A7A87FF68751256D434851E5DDD3C4F3B4F9DAB8736A560D40C2AFB8AEC |
| GoogleTest | [v1.15.2](https://codeload.github.com/google/googletest/zip/refs/tags/v1.15.2) | F179EC217F9B3B3F3C6E8B02D3E7EDA997B49E4CE26D6B235C9053BEC9C0BF9F |
| Lato-Italic.ttf | [Google Fonts](https://raw.githubusercontent.com/google/fonts/main/ofl/lato/Lato-Italic.ttf) | E399C44EFE1387100531D26C7E4800C5D12251B890D6654A3098C7C679CB1786 |
| OFL.txt | [Google Fonts](https://raw.githubusercontent.com/google/fonts/main/ofl/lato/OFL.txt) | 74BA064D03F1F1C4A952DA936C3EB71866C34404916734DE3CAE73B34357E59E |

- GLAD 2.0.8 用源码自带的 OpenGL 规范生成，配置为 OpenGL 3.3 Core、C、零扩展。生成结果在 glad/include 和 glad/src，构建时无需重新生成。
- stb_image 2.34 沿用项目原有的 include/stb_image.h。Assimp 使用自带的 zlib 等源码。各库许可证保留在相应子目录中。
- GoogleTest 仅保留 googletest 构建所需的 CMake、头文件与源码，不包含 googlemock、上游测试、样例和文档；许可证保留在 third_party/googletest/LICENSE。
- Portions of this software are copyright © 2026 The FreeType Project (www.freetype.org). All rights reserved. See freetype/docs/FTL.TXT.
- Lato Italic 与授权文件位于 resources/fonts。模型、天空盒和原有贴图均来自用户提供的压缩包。
- Dear ImGui [v1.93.1](https://codeload.github.com/ocornut/imgui/zip/refs/tags/v1.93.1) 归档 SHA-256 为 46995BE2B3185C6132491673635945B0B18B22A4D28F31EF0E6F331AC165A267。使用 GLFW 与 OpenGL 3 后端。调试器读取本机 Windows 的微软雅黑字体，未分发该字体。
