# OpenPBR Viewer

A real-time physically based renderer in C++20 and OpenGL 4.6. It loads glTF 2.0 models and lights them with an HDR environment, and its output is checked pixel by pixel against the Khronos glTF Sample Viewer. The goal is a real-time [OpenPBR](https://github.com/AcademySoftwareFoundation/OpenPBR) material model whose accuracy is measured against a path-traced reference.

![DamagedHelmet turning once in front of a blurred outdoor environment](docs/media/turntable.gif)

[Full-quality video (1080p MP4)](docs/media/turntable.mp4)

**Status:** Phase 1 of 8 is complete: a glTF viewer with image-based lighting. Phase 2, the OpenPBR base material, is in progress. Materials are now stored and edited as OpenPBR parameters, but are still shaded with the glTF metal/rough model. Next: OpenPBR shading for metals and dielectrics.

## Features

- **glTF 2.0 metal/rough materials:** base colour, metallic, roughness, normal, occlusion and emissive maps, MikkTSpace tangents, and the opaque, mask and blend alpha modes.
- **OpenPBR parameters:** glTF materials are translated to OpenPBR parameters when a file loads. The Material window edits the ones the shader uses so far: `base_weight`, `base_color`, `base_metalness`, `specular_roughness`, `emission_luminance` and `emission_color`.
- **Image-based lighting:** split-sum approximation with multiple-scattering energy compensation. The irradiance map, prefiltered reflections and BRDF table are computed on the GPU with compute shaders.
- **Direct lighting:** an optional sun and point light, using GGX with height-correlated Smith visibility.
- **HDR pipeline:** floating-point render target, exposure control, and Khronos PBR Neutral or ACES tone mapping.
- **Smooth edges:** multisampling with 2, 4 or 8 samples per pixel (4 by default). Each sample is tone mapped before averaging, so edges next to bright highlights stay smooth, and cut-out textures are smoothed too.
- **Shader hot reload:** saving a drawing shader updates the picture within a second. If it has an error, the message appears in the window and the previous version keeps running.
- **Checking tools:** a white furnace test, plus debug views for each material input and each lighting term.
- **Repeatable captures:** screenshots and turntables from the command line, at any size up to what the GPU supports.

## Accuracy

The same model, camera and environment rendered in both viewers at 1280 x 720:

| Model | What it checks | Mean difference (of 255) | PSNR |
| --- | --- | --- | --- |
| DamagedHelmet | A complete textured asset | 1.95 | 39.9 dB |
| MetalRoughSpheres | The metallic and roughness range | 1.77 | 41.2 dB |
| OrientationTest | Node rotations and axes | 1.87 | 41.2 dB |
| TextureCoordinateTest | Texture coordinate origin | 2.22 | 38.9 dB |
| NormalTangentMirrorTest | Tangents with mirrored UVs | 1.74 | 41.2 dB |
| AlphaBlendModeTest | Alpha modes and cutoff | 1.95 | 38.7 dB |

Measured over the whole frame, background included, with [tools/compare_images.py](tools/compare_images.py) against captures of the [hosted Sample Viewer](https://github.khronos.org/glTF-Sample-Viewer-Release/) at its default settings. This viewer's captures use `--msaa 1`, because the Sample Viewer does not smooth edges. A higher PSNR means a closer match.

![This viewer, the Khronos Sample Viewer, and their difference amplified four times](docs/media/damaged-helmet-comparison.png)

*Left to right: this viewer, the Sample Viewer, and the difference amplified 4 times.*

### Where the difference comes from

Much of the remaining difference comes from two shortcuts in the Sample Viewer:

- **Display curve:** it encodes colours with `pow(color, 1/2.2)` instead of the exact sRGB curve, which makes dark surfaces slightly brighter.
- **Sky box:** it draws the sky as a box two units wide with the camera slightly behind the centre, so the background looks about 10% too wide.

This viewer does neither by default. The `--match-khronos` option copies both, and turns edge smoothing off, to measure how much they account for:

| Model | Mean difference: `--msaa 1` | With `--match-khronos` | PSNR: `--msaa 1` | With `--match-khronos` |
| --- | --- | --- | --- | --- |
| DamagedHelmet | 1.95 | 0.88 | 39.9 dB | 45.8 dB |
| MetalRoughSpheres | 1.77 | 0.80 | 41.2 dB | 46.7 dB |
| OrientationTest | 1.87 | 0.94 | 41.2 dB | 47.1 dB |
| TextureCoordinateTest | 2.22 | 0.58 | 38.9 dB | 50.3 dB |
| NormalTangentMirrorTest | 1.74 | 0.77 | 41.2 dB | 46.0 dB |
| AlphaBlendModeTest | 1.95 | 0.97 | 38.7 dB | 41.0 dB |

The mean difference falls by 50 to 74%, depending on the model.

### Edge smoothing

Each 1280 x 720 capture compared with a nearly perfect image, made by rendering at six times the size and shrinking the result. The numbers are PSNR, so higher is closer:

| Model | Off | 2 samples | 4 samples (default) | 8 samples |
| --- | --- | --- | --- | --- |
| DamagedHelmet | 36.9 dB | 39.9 dB | 42.0 dB | 42.5 dB |
| MetalRoughSpheres | 40.2 dB | 43.8 dB | 46.5 dB | 47.6 dB |

## Build

You need CMake 3.25 or newer, Ninja, Git, a C++20 compiler and a GPU with OpenGL 4.6. The first configure needs an internet connection: it downloads the libraries, test models and environments.

### Windows

With Visual Studio 2026 and "Desktop development with C++", open the folder in Visual Studio, or run this in Developer PowerShell. With MinGW-w64, any terminal works as long as GCC and Ninja are on the `PATH`.

    cmake --preset release
    cmake --build --preset release
    .\build\release\viewer.exe

### Arch Linux

    sudo pacman -S --needed base-devel cmake ninja git wayland libxkbcommon libx11 libxcursor libxi libxinerama libxrandr
    cmake --preset release && cmake --build --preset release
    ./build/release/viewer

## Use

Drag with the left mouse button to orbit and scroll to zoom. Drop a `.glb`, `.gltf` or `.hdr` file on the window to open it. F12 saves a screenshot.

The Material window edits the OpenPBR parameters of the model's materials live; pick which material under "Edit". The Sphere button opens a plain sphere, the clearest place to see what each parameter does.

To work on the shaders, edit the files in `assets/shaders` while the viewer runs. Compute shaders (`.comp`) and `ibl_common.glsl` are only read at startup, so restart the viewer after changing those.

The examples below write `viewer` for the path to the program. `viewer --help` lists every option.

    # Open a model from a chosen angle
    viewer model.glb --yaw 30 --pitch 15

    # Save one frame and quit
    viewer --size 1280x720 --screenshot helmet.png

    # Open the test sphere as copper; --set changes an OpenPBR parameter and can be repeated
    viewer sphere --set base_metalness=1 --set base_color=0.94,0.62,0.52

    # Choose the samples per pixel for smooth edges: 1 (off), 2, 4 or 8
    viewer model.glb --msaa 8

    # Save only the specular lighting
    viewer --view specular --screenshot specular.png

    # Save 300 frames of one full turn into turntable/
    viewer --size 3840x2160 --pitch 10 --distance -3 --turntable 300

    # Copy the Sample Viewer's display curve and sky box, for comparisons only
    viewer model.glb --size 1280x720 --match-khronos --screenshot matched.png

To compare two images of the same size (needs `pip install pillow numpy`). For comparisons with the Sample Viewer, capture with `--msaa 1` or `--match-khronos`:

    python tools/compare_images.py ours.png reference.png --out compare

This prints the differences and writes a heatmap, a side-by-side strip and a flicker GIF.

## Credits

- **DamagedHelmet** by theblueturtle_ ([CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/)), rebuilt and converted to glTF by ctxwing ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)). It appears in the images and video above, so they are for non-commercial use only.
- **Test models** from the [Khronos glTF Sample Assets](https://github.com/KhronosGroup/glTF-Sample-Assets). MetalRoughSpheres, NormalTangentMirrorTest and AlphaBlendModeTest by Ed Mackey, Analytical Graphics (CC BY 4.0); TextureCoordinateTest by Ed Mackey, Analytical Graphics (CC0); OrientationTest by Khronos (CC BY 4.0).
- **Cannon Exterior** environment by Greg Zaal, Poly Haven (CC0).
- **Studio Neutral** environment by Amazon, distributed by Khronos (CC BY 4.0).
- **Libraries:** [GLFW](https://github.com/glfw/glfw), [GLM](https://github.com/g-truc/glm), [Dear ImGui](https://github.com/ocornut/imgui), [cgltf](https://github.com/jkuhlmann/cgltf), [MikkTSpace](https://github.com/mmikk/MikkTSpace), [stb](https://github.com/nothings/stb) and [glad](https://github.com/Dav1dde/glad).

## Licence

The source code is [MIT](LICENSE). The models and environments keep their own licences, listed above.
