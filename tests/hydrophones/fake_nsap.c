// A stand-in for NSAP (sh5.act) that exports the values the mod reads. LACKING: without the layer's effect.
#define EXPORT __declspec(dllexport)
#ifndef LACKING
EXPORT float CalcEffectHydroThermalLayers;
#endif
EXPORT float CalcEffectHydroUbootNearSurface;
EXPORT void *AddressOfUbootDepth;
EXPORT float ThermalLayerCurrentDepth;
