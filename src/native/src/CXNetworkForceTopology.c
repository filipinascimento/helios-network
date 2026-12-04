#include "CXNetwork.h"
#include <math.h>

typedef struct {
	void *data;
	size_t bytes;
} CXForceTopologyStorage;

typedef struct CXForceTopology {
	CXForceTopologyStorage nodeData;
	CXForceTopologyStorage neighbors;
	CXForceTopologyStorage neighborEdges;
	CXForceTopologyStorage umapScalars;
	uint32_t nodeCapacity;
	uint32_t neighborCount;
	CXBool valid;
} CXForceTopology;

static CXBool CXForceTopologyReserve(CXForceTopologyStorage *storage, uint64_t bytes) {
	if (bytes == 0) {
		free(storage->data);
		*storage = (CXForceTopologyStorage){0};
	} else if (bytes > storage->bytes) {
		if (bytes > SIZE_MAX) return CXFalse;
		void *data = realloc(storage->data, (size_t)bytes);
		if (!data) return CXFalse;
		*storage = (CXForceTopologyStorage){data, (size_t)bytes};
	}
	return CXTrue;
}

static inline CXBool CXForceTopologyEdge(CXNetworkRef network, const uint32_t *mask, CXIndex id, CXEdge *edge) {
	if (id >= network->edgeCapacity) return CXFalse;
	*edge = network->edges[id];
	return edge->from < network->nodeCapacity && edge->to < network->nodeCapacity
		&& edge->from != edge->to && mask[edge->from] && mask[edge->to];
}

/* Match the layout's reads from the flattened numeric attribute view. */
static inline double CXForceTopologyScalar(CXAttributeRef attribute, CXIndex index) {
	if (!attribute || !attribute->data || !attribute->dimension || index / attribute->dimension >= attribute->capacity) return 0;
	const void *data = attribute->data;
	double value;
	switch (attribute->type) {
		case CXBooleanAttributeType: return ((const uint8_t *)data)[index];
		case CXIntegerAttributeType:
		case CXDataAttributeCategoryType: return ((const int32_t *)data)[index];
		case CXUnsignedIntegerAttributeType: return ((const uint32_t *)data)[index];
		case CXBigIntegerAttributeType: return (double)((const int64_t *)data)[index];
		case CXUnsignedBigIntegerAttributeType: return (double)((const uint64_t *)data)[index];
		case CXFloatAttributeType: value = ((const float *)data)[index]; break;
		case CXDoubleAttributeType: value = ((const double *)data)[index]; break;
		default: return 0;
	}
	return isfinite(value) ? value : 0;
}

CXBool CXNetworkPrepareForceTopology(CXNetworkRef network, CXNodeSelectorRef nodes, CXEdgeSelectorRef edges,
		CXBool includeEdgeIds, double umapEpochs, CXAttributeRef edgeWeight, CXAttributeRef nodeMass) {
	if (!network || network->nodeCapacity > UINT32_MAX) return CXFalse;
	if (!network->forceTopology) network->forceTopology = calloc(1, sizeof(CXForceTopology));
	CXForceTopology *packed = network->forceTopology;
	if (!packed) return CXFalse;
	packed->valid = CXFalse;
	const CXIndex *nodeIds = nodes ? nodes->indices : NULL;
	const CXIndex *edgeIds = edges ? edges->indices : CXNetworkActiveEdgeIndices(network);
	const CXSize edgeCount = edges ? edges->count : network->edgeCount;
	if ((nodes && nodes->count && !nodeIds) || (edgeCount && !edgeIds)) return CXFalse;
	const uint32_t capacity = (uint32_t)network->nodeCapacity;
	const CXBool umap = umapEpochs > 0;
	if (!CXForceTopologyReserve(&packed->nodeData, (uint64_t)capacity * 3 * sizeof(uint32_t))) return CXFalse;
	if (capacity == 0) {
		CXForceTopologyReserve(&packed->neighbors, 0);
		CXForceTopologyReserve(&packed->neighborEdges, 0);
		CXForceTopologyReserve(&packed->umapScalars, 0);
		packed->nodeCapacity = 0;
		packed->neighborCount = 0;
		packed->valid = CXTrue;
		return CXTrue;
	}
	uint32_t *mask = packed->nodeData.data;
	uint32_t *starts = mask + capacity;
	uint32_t *counts = starts + capacity;
	memset(counts, 0, capacity * sizeof(*counts));
	if (nodes) {
		memset(mask, 0, capacity * sizeof(*mask));
		for (CXSize i = 0; i < nodes->count; ++i) {
			if (nodeIds[i] < capacity) mask[nodeIds[i]] = 1;
		}
	} else {
		for (uint32_t i = 0; i < capacity; ++i) mask[i] = network->nodeActive[i] != 0;
	}

	/* Per-node containers don't preserve global active edge order after promotions or hash-map iteration. */
	double maxWeight = 0;
	if (umap) {
		for (CXSize i = 0; i < edgeCount; ++i) {
			CXEdge edge;
			if (!CXForceTopologyEdge(network, mask, edgeIds[i], &edge)) continue;
			double weight = CXForceTopologyScalar(edgeWeight, edgeIds[i]);
			if (weight > maxWeight) maxWeight = weight;
		}
	}
	const double minWeight = umap ? maxWeight / umapEpochs : 0;
	uint64_t neighborCount = 0;
	for (CXSize i = 0; i < edgeCount; ++i) {
		CXEdge edge;
		if (!CXForceTopologyEdge(network, mask, edgeIds[i], &edge)) continue;
		if (umap) {
			double weight = CXForceTopologyScalar(edgeWeight, edgeIds[i]);
			if (!(weight > 0) || weight < minWeight) continue;
		}
		neighborCount += 2;
		if (neighborCount > UINT32_MAX) return CXFalse;
		++counts[edge.from];
		++counts[edge.to];
	}
	if (!CXForceTopologyReserve(&packed->neighbors, neighborCount * sizeof(uint32_t)) ||
		!CXForceTopologyReserve(&packed->neighborEdges, includeEdgeIds ? neighborCount * sizeof(uint32_t) : 0) ||
		!CXForceTopologyReserve(&packed->umapScalars, umap ? (capacity + neighborCount) * sizeof(float) : 0)) return CXFalse;
	uint32_t *neighbors = packed->neighbors.data;
	uint32_t *neighborEdges = includeEdgeIds ? packed->neighborEdges.data : NULL;
	float *mass = umap ? packed->umapScalars.data : NULL;
	float *weights = mass ? mass + capacity : NULL;
	if (mass) memset(mass, 0, capacity * sizeof(*mass));
	/* Fill with forward cursors so each neighbor list retains active edge order. */
	uint32_t offset = 0;
	for (uint32_t node = 0; node < capacity; ++node) {
		starts[node] = offset;
		offset += counts[node];
	}
	if (neighborCount) {
		for (CXSize i = 0; i < edgeCount; ++i) {
			const CXIndex id = edgeIds[i];
			CXEdge edge;
			if (!CXForceTopologyEdge(network, mask, id, &edge)) continue;
			double weight = 0;
			if (umap) {
				weight = CXForceTopologyScalar(edgeWeight, id);
				if (!(weight > 0) || weight < minWeight) continue;
			}
			const uint32_t from = starts[edge.from]++;
			const uint32_t to = starts[edge.to]++;
			neighbors[from] = (uint32_t)edge.to;
			neighbors[to] = (uint32_t)edge.from;
			if (neighborEdges) {
				if (id > UINT32_MAX) return CXFalse;
				neighborEdges[from] = neighborEdges[to] = (uint32_t)id;
			}
			if (umap) {
				weights[from] = weights[to] = (float)(weight / maxWeight);
				if (!nodeMass) {
					mass[edge.from] = (float)((double)mass[edge.from] + weight);
					mass[edge.to] = (float)((double)mass[edge.to] + weight);
				}
			}
		}
	}
	/* End offsets are the following node's start. Keep counts in place for the GPU upload. */
	if (neighborCount) {
		memmove(starts + 1, starts, (capacity - 1) * sizeof(*starts));
		starts[0] = 0;
	}

	if (umap && nodeMass) {
		for (uint32_t node = 0; node < capacity; ++node) {
			double value = CXForceTopologyScalar(nodeMass, node);
			mass[node] = value > 0 ? (float)value : 0;
		}
	}
	packed->nodeCapacity = capacity;
	packed->neighborCount = (uint32_t)neighborCount;
	packed->valid = CXTrue;
	return CXTrue;
}

const void *CXNetworkForceTopologyBuffer(CXNetworkRef network, CXForceTopologyBuffer buffer) {
	const CXForceTopology *packed = network ? network->forceTopology : NULL;
	if (!packed || !packed->valid || !packed->nodeCapacity) return NULL;
	const uint32_t *nodeData = packed->nodeData.data;
	switch (buffer) {
		case CXForceTopologyActiveMask: return nodeData;
		case CXForceTopologyStarts: return nodeData + packed->nodeCapacity;
		case CXForceTopologyCounts: return nodeData + (size_t)packed->nodeCapacity * 2;
		case CXForceTopologyNeighbors: return packed->neighbors.data;
		case CXForceTopologyNeighborEdges: return packed->neighborEdges.data;
		case CXForceTopologyUmapScalars: return packed->umapScalars.data;
	}
	return NULL;
}

uint32_t CXNetworkForceTopologyNeighborCount(CXNetworkRef network) {
	const CXForceTopology *packed = network ? network->forceTopology : NULL;
	return packed && packed->valid ? packed->neighborCount : 0;
}

double CXNetworkForceTopologyAllocatedBytes(CXNetworkRef network) {
	const CXForceTopology *packed = network ? network->forceTopology : NULL;
	return packed ? (double)sizeof(*packed) + packed->nodeData.bytes + packed->neighbors.bytes
		+ packed->neighborEdges.bytes + packed->umapScalars.bytes : 0;
}

void CXNetworkDisposeForceTopology(CXNetworkRef network) {
	CXForceTopology *packed = network->forceTopology;
	if (!packed) return;
	free(packed->nodeData.data);
	free(packed->neighbors.data);
	free(packed->neighborEdges.data);
	free(packed->umapScalars.data);
	free(packed);
	network->forceTopology = NULL;
}
