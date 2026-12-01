#pragma once
#ifndef IDIRECT3DDEVICE9HOOK_H
#define IDIRECT3DDEVICE9HOOK_H

#include <d3d9.h>

// Replaces three entries in the real device's vtable (Reset, Present and
// EndScene). The game keeps its own device pointer and every other method is
// called directly in d3d9.dll, so nothing is proxied and no clone object is
// created.
void D3D9Hook_Install(IDirect3DDevice9 *pDevice);

#endif
