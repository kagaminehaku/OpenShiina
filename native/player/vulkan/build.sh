#!/bin/bash
# The GPU mode's Vulkan compute shaders (platform/VulkanAccelerator) made into SPIR-V, beside their
# sources: the Switch's kernels (player/compute, player/shaders) with their parameters as push
# constants. CMake puts the .spv files in the program; run this after changing a .comp file
# (glslangValidator: MSYS2's mingw-w64-ucrt-x86_64-glslang, or the Vulkan SDK's).
set -e
cd "$(dirname "$0")"
for shader in *.comp; do
    glslangValidator -V --target-env vulkan1.1 -S comp -o "${shader%.comp}.spv" "$shader"
done
