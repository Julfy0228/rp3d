#pragma once

namespace assets
{
    struct Asset
    {
        const char* name;
        const unsigned char* data;
        int size;
    };

    extern const Asset jetbrains_mono, lucide;
    extern const Asset scene_vert, scene_frag, grid_vert, grid_frag;
    extern const Asset selection_mask_vert, selection_mask_frag, fullscreen_vert, outline_composite_frag;
}
