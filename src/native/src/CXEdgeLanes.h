#ifndef CX_EDGE_LANES_INTERNAL_H
#define CX_EDGE_LANES_INTERNAL_H
#include "CXNetwork.h"

CXBool CXEdgeLanesAdd(CXNetworkRef network, CXIndex id);
void CXEdgeLanesRemove(CXNetworkRef network, CXIndex id);
void CXEdgeLanesResized(CXNetworkRef network);
#endif
