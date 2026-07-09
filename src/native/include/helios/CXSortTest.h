#ifndef CXNetwork_CXSortTest_h
#define CXNetwork_CXSortTest_h

#include "CXBasicArrays.h"

CX_WASM_EXPORT void CXTestSortIntegers(CXInteger* data, CXSize count, CXComparisonResult order);
CX_WASM_EXPORT void CXTestSortUIntegers(CXUInteger* data, CXSize count, CXComparisonResult order);
CX_WASM_EXPORT void CXTestSortFloats(CXFloat* data, CXSize count, CXComparisonResult order);
CX_WASM_EXPORT void CXTestSortDoubles(CXDouble* data, CXSize count, CXComparisonResult order);
CX_WASM_EXPORT void CXTestSortFloatsWithIndices(CXFloat* data, CXUInteger* indices, CXSize count);
CX_WASM_EXPORT void CXTestSortDoublesWithIndices(CXDouble* data, CXUInteger* indices, CXSize count);
CX_WASM_EXPORT void CXTestSortIndicesWithFloats(CXInteger* indices, CXFloat* data, CXSize count);
CX_WASM_EXPORT void CXTestSortIndicesWithDoubles(CXInteger* indices, CXDouble* data, CXSize count);

#endif
