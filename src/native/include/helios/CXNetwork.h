//
//  CXNetwork.h
//  Helios Network Core
//
//  High-performance graph container designed for WebAssembly interop. Nodes,
//  edges, and attributes are stored in linear memory to make sharing with
//  JavaScript easy and efficient.
//

#ifndef CXNetwork_CXNetwork_h
#define CXNetwork_CXNetwork_h

#include "CXCommons.h"
#include "CXDictionary.h"
#include "CXIndexManager.h"
#include "CXNeighborStorage.h"
#include "CXSet.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CXNetwork_INITIAL_NODE_CAPACITY
#define CXNetwork_INITIAL_NODE_CAPACITY 128
#endif

#ifndef CXNetwork_INITIAL_EDGE_CAPACITY
#define CXNetwork_INITIAL_EDGE_CAPACITY 256
#endif

#ifndef CXDefaultNeighborStorage
#define CXDefaultNeighborStorage CXNeighborListType
#endif

#ifndef CXNETWORK_VERSION_MAJOR
#define CXNETWORK_VERSION_MAJOR 0
#endif

#ifndef CXNETWORK_VERSION_MINOR
#define CXNETWORK_VERSION_MINOR 12
#endif

#ifndef CXNETWORK_VERSION_PATCH
#define CXNETWORK_VERSION_PATCH 1
#endif

#ifndef CXNETWORK_VERSION_STRING
#define CXNETWORK_VERSION_STRING "0.12.1"
#endif

/**
 * Enumerates the supported attribute payload types. Values should match the
 * constants surfaced to the JavaScript bindings so the two layers stay in sync.
 */
typedef enum {
	CXStringAttributeType = 0,
	CXBooleanAttributeType = 1,
	CXFloatAttributeType = 2,
	CXIntegerAttributeType = 3,
	CXUnsignedIntegerAttributeType = 4,
	CXDoubleAttributeType = 5,
	CXDataAttributeCategoryType = 6,
	CXDataAttributeType = 7,
	CXJavascriptAttributeType = 8,
	CXBigIntegerAttributeType = 9,
	CXUnsignedBigIntegerAttributeType = 10,
	CXDataAttributeMultiCategoryType = 11,
	CXUnknownAttributeType = 255
} CXAttributeType;

typedef enum {
	CXAttributeScopeNode = 0,
	CXAttributeScopeEdge = 1,
	CXAttributeScopeNetwork = 2
} CXAttributeScope;

typedef enum {
	CX_CATEGORY_SORT_NONE = 0,
	CX_CATEGORY_SORT_FREQUENCY = 1,
	CX_CATEGORY_SORT_ALPHABETICAL = 2,
	CX_CATEGORY_SORT_NATURAL = 3
} CXCategorySortOrder;

/**
 * Finite-difference strategies used when estimating multiscale dimension from
 * concentric ball growth.
 */
typedef enum {
	CXDimensionForwardDifferenceMethod = 0,
	CXDimensionBackwardDifferenceMethod = 1,
	CXDimensionCentralDifferenceMethod = 2,
	CXDimensionLeastSquaresDifferenceMethod = 3
} CXDimensionDifferenceMethod;

typedef enum {
	CXNeighborDirectionOut = 0,
	CXNeighborDirectionIn = 1,
	CXNeighborDirectionBoth = 2
} CXNeighborDirection;

typedef enum {
	CXStrengthMeasureSum = 0,
	CXStrengthMeasureAverage = 1,
	CXStrengthMeasureMaximum = 2,
	CXStrengthMeasureMinimum = 3
} CXStrengthMeasure;

typedef enum {
	CXClusteringCoefficientUnweighted = 0,
	CXClusteringCoefficientOnnela = 1,
	CXClusteringCoefficientNewman = 2
} CXClusteringCoefficientVariant;

typedef enum {
	CXMeasurementExecutionAuto = 0,
	CXMeasurementExecutionSingleThread = 1,
	CXMeasurementExecutionParallel = 2
} CXMeasurementExecutionMode;

typedef struct CXMultiCategoryBuffer {
	uint32_t *offsets;
	uint32_t *ids;
	float *weights;
	CXSize entryCount;
	CXSize entryCapacity;
	CXBool hasWeights;
} CXMultiCategoryBuffer;

/**
 * Describes a single attribute buffer stored in linear memory. Attributes can
 * be associated with nodes, edges, or the network as a whole.
 */
typedef struct CXAttribute {
	CXAttributeType type;
	CXSize dimension;
	CXSize elementSize;
	CXSize stride;
	CXSize capacity;
	uint8_t *data;
	CXStringDictionaryRef categoricalDictionary;
	CXMultiCategoryBuffer *multiCategory;
	CXBool usesJavascriptShadow;
	uint64_t version;
} CXAttribute;

typedef CXAttribute* CXAttributeRef;

/**
 * Holds adjacency information for a node, tracking both incoming and outgoing
 * relationships via neighbor containers.
 */
typedef struct {
	CXNeighborContainer inNeighbors;
	CXNeighborContainer outNeighbors;
} CXNodeRecord;

typedef struct {
	CXIndex index;
	CXSize position;
} CXIndexPromotionEntry;

typedef struct CXNetwork {
	CXBool isDirected;
	CXSize nodeCount;
	CXSize edgeCount;
	CXSize nodeCapacity;
	CXSize edgeCapacity;

	CXNodeRecord *nodes;
	CXBool *nodeActive;
	CXEdge *edges;
	CXBool *edgeActive;

	CXIndexManagerRef nodeIndexManager;
	CXIndexManagerRef edgeIndexManager;

	CXStringDictionaryRef nodeAttributes;
	CXStringDictionaryRef edgeAttributes;
	CXStringDictionaryRef networkAttributes;
	CXIndex *nodeIndexBuffer;
	CXSize nodeIndexBufferCount;
	CXSize nodeIndexBufferCapacity;
	CXBool nodeIndexBufferDirty;
	CXSize *nodeIndexPositions;
	CXSize nodeIndexPositionsCapacity;
	CXBool nodeIndexPositionsDirty;
	CXIndex *edgeIndexBuffer;
	CXSize edgeIndexBufferCount;
	CXSize edgeIndexBufferCapacity;
	CXBool edgeIndexBufferDirty;
	CXSize *edgeIndexPositions;
	CXSize edgeIndexPositionsCapacity;
	CXBool edgeIndexPositionsDirty;
	CXIndexPromotionEntry *promotionScratch;
	CXSize promotionScratchCapacity;
	CXSize nodeValidStart;
	CXSize nodeValidEnd;
	CXBool nodeValidRangeDirty;
	CXSize edgeValidStart;
	CXSize edgeValidEnd;
	CXBool edgeValidRangeDirty;
	uint64_t nodeTopologyVersion;
	uint64_t edgeTopologyVersion;
	struct CXForceTopology *forceTopology;
	struct CXEdgeLaneIndex *edgeLanes;
	CXBool edgeLaneTailAllocated;
} CXNetwork;

typedef CXNetwork* CXNetworkRef;

/**
 * Selector utilities expose compact buffers of node or edge indices that can be
 * shared with external callers without copying the entire network.
 */
typedef struct {
	CXIndex *indices;
	CXSize count;
	CXSize capacity;
} CXSelector;

typedef CXSelector* CXNodeSelectorRef;
typedef CXSelector* CXEdgeSelectorRef;

typedef enum {
	CXForceTopologyActiveMask,
	CXForceTopologyStarts,
	CXForceTopologyCounts,
	CXForceTopologyNeighbors,
	CXForceTopologyNeighborEdges,
	CXForceTopologyUmapScalars
} CXForceTopologyBuffer;

/** Packs bidirectional, non-self adjacency in active edge order. Null selectors use the current native active indices. */
CX_WASM_EXPORT CXBool CXNetworkPrepareForceTopology(CXNetworkRef network, CXNodeSelectorRef nodes, CXEdgeSelectorRef edges, CXBool includeEdgeIds, double umapEpochs, CXAttributeRef edgeWeight, CXAttributeRef nodeMass);
/** Returns a borrowed packed buffer, valid until the next preparation or network destruction. */
CX_WASM_EXPORT const void *CXNetworkForceTopologyBuffer(CXNetworkRef network, CXForceTopologyBuffer buffer);
/** Returns the number of entries in the prepared neighbor array, or zero without a valid topology. */
CX_WASM_EXPORT uint32_t CXNetworkForceTopologyNeighborCount(CXNetworkRef network);
/** Returns the total bytes allocated for the cached topology and its buffers. */
CX_WASM_EXPORT double CXNetworkForceTopologyAllocatedBytes(CXNetworkRef network);
/** Releases storage owned by the cached force topology. */
void CXNetworkDisposeForceTopology(CXNetworkRef network);

/** Build the optional pair index on first use, then flush only edited groups.
 * Signed float lanes follow the endpoint array. Returns 1 if parallel pairs
 * exist, 0 otherwise, or -1 if allocation failed. Borrow views after preparation. */
CX_WASM_EXPORT int CXNetworkPrepareEdgeLanes(CXNetworkRef network);
/** Opt in to parallel (bit 0) and loop (bit 1) indexing. Result flags report
 * parallel groups, repeated loops and any loop, respectively; -1 on failure. */
CX_WASM_EXPORT int CXNetworkPrepareEdgeRoutes(CXNetworkRef network, unsigned mode);
/** Stop tracking edits and release the pair index and upload journal. */
CX_WASM_EXPORT void CXNetworkReleaseEdgeLanes(CXNetworkRef network);
/** Incremental upload journal in pages of 32 endpoint texels. -1 requests a full upload. */
CX_WASM_EXPORT int CXNetworkEdgeLanePageCount(CXNetworkRef network);
/** Borrow the indices of dirty pages until the next topology edit or acknowledgment. */
CX_WASM_EXPORT const uint32_t *CXNetworkEdgeLanePages(CXNetworkRef network);
/** Clear the journal after uploading the lane snapshot. Returns CXFalse if tracking is unavailable. */
CX_WASM_EXPORT CXBool CXNetworkAcknowledgeEdgeLanes(CXNetworkRef network);

/**
 * Evaluates a query string against the network, populating the provided selector.
 * Returns CXFalse on parse or evaluation errors. Use CXNetworkQueryLastError*
 * to retrieve details about the last failure.
 */
CX_WASM_EXPORT CXBool CXNetworkSelectNodesByQuery(CXNetworkRef network, const CXString query, CXNodeSelectorRef selector);
/** Evaluates a query string against edges, populating the provided edge selector. */
CX_WASM_EXPORT CXBool CXNetworkSelectEdgesByQuery(CXNetworkRef network, const CXString query, CXEdgeSelectorRef selector);
/** Returns the most recent query parser/evaluator error message for this thread. */
CX_WASM_EXPORT const CXString CXNetworkQueryLastErrorMessage(void);
/** Returns the byte offset for the most recent query parser/evaluator error. */
CX_WASM_EXPORT CXSize CXNetworkQueryLastErrorOffset(void);

// Metadata
/** Returns the semantic version string for the compiled library (e.g. "1.2.3"). */
CX_WASM_EXPORT const char* CXNetworkVersionString(void);
/** Returns the last non-fatal serialization warning emitted by a save/load helper. */
CX_WASM_EXPORT const char* CXNetworkSerializationLastWarningMessage(void);
/** Clears the shared serialization warning buffer. */
CX_EXTERN void CXNetworkSerializationWarningClear(void);
/** Appends a formatted message to the shared serialization warning buffer. */
CX_EXTERN void CXNetworkSerializationWarningAppend(const char *fmt, ...);

// Network lifecycle
/** Allocates a new network with default capacities. */
CX_WASM_EXPORT CXNetworkRef CXNewNetwork(CXBool isDirected);
/** Allocates a new network with explicit node/edge capacities. */
CX_WASM_EXPORT CXNetworkRef CXNewNetworkWithCapacity(CXBool isDirected, CXSize initialNodeCapacity, CXSize initialEdgeCapacity);
/** Releases all resources owned by a network. */
CX_WASM_EXPORT void CXFreeNetwork(CXNetworkRef network);

// Capacity queries
/** Returns the number of active nodes currently stored. */
CX_WASM_EXPORT CXSize CXNetworkNodeCount(CXNetworkRef network);
/** Returns the number of active edges currently stored. */
CX_WASM_EXPORT CXSize CXNetworkEdgeCount(CXNetworkRef network);
/** Returns the allocated node capacity (useful for buffer sizing). */
CX_WASM_EXPORT CXSize CXNetworkNodeCapacity(CXNetworkRef network);
/** Returns the allocated edge capacity. */
CX_WASM_EXPORT CXSize CXNetworkEdgeCapacity(CXNetworkRef network);
/** Returns the current node free-list size (recycled indices). */
CX_WASM_EXPORT CXSize CXNetworkNodeFreeListCount(CXNetworkRef network);
/** Returns the allocated node free-list capacity (reserved slots). */
CX_WASM_EXPORT CXSize CXNetworkNodeFreeListCapacity(CXNetworkRef network);
/** Returns the current edge free-list size (recycled indices). */
CX_WASM_EXPORT CXSize CXNetworkEdgeFreeListCount(CXNetworkRef network);
/** Returns the allocated edge free-list capacity (reserved slots). */
CX_WASM_EXPORT CXSize CXNetworkEdgeFreeListCapacity(CXNetworkRef network);
/** Returns CXTrue when the network treats edges as directed. */
CX_WASM_EXPORT CXBool CXNetworkIsDirected(CXNetworkRef network);
/**
 * Writes active node indices into caller-provided storage. When `capacity` is
 * insufficient the required size is returned and no writes occur.
 */
CX_WASM_EXPORT CXSize CXNetworkWriteActiveNodes(CXNetworkRef network, CXIndex *dst, CXSize capacity);
/** Returns a stable buffer of active node indices in native active order. */
CX_WASM_EXPORT const CXIndex* CXNetworkActiveNodeIndices(CXNetworkRef network);
/** Returns the number of entries in the stable active node index buffer. */
CX_WASM_EXPORT CXSize CXNetworkActiveNodeIndexCount(CXNetworkRef network);
/** Moves active node indices to the end of the native active order, preserving batch order. */
CX_WASM_EXPORT CXBool CXNetworkPromoteActiveNodesToRenderEnd(
	CXNetworkRef network,
	const CXIndex *indices,
	CXSize count,
	CXSize *changedStart,
	CXSize *changedCount
);
/**
 * Writes active edge indices into caller-provided storage. When `capacity` is
 * insufficient the required size is returned and no writes occur.
 */
CX_WASM_EXPORT CXSize CXNetworkWriteActiveEdges(CXNetworkRef network, CXIndex *dst, CXSize capacity);
/** Returns a stable buffer of active edge indices in native active order. */
CX_WASM_EXPORT const CXIndex* CXNetworkActiveEdgeIndices(CXNetworkRef network);
/** Returns the number of entries in the stable active edge index buffer. */
CX_WASM_EXPORT CXSize CXNetworkActiveEdgeIndexCount(CXNetworkRef network);
/** Moves active edge indices to the end of the native active order, preserving batch order. */
CX_WASM_EXPORT CXBool CXNetworkPromoteActiveEdgesToRenderEnd(
	CXNetworkRef network,
	const CXIndex *indices,
	CXSize count,
	CXSize *changedStart,
	CXSize *changedCount
);
/** Moves active edges incident to the supplied active nodes to the end of the native active edge order. */
CX_WASM_EXPORT CXBool CXNetworkPromoteActiveEdgesForNodesToRenderEnd(
	CXNetworkRef network,
	const CXIndex *nodeIndices,
	CXSize nodeCount,
	CXNeighborDirection direction,
	CXSize *changedStart,
	CXSize *changedCount
);
/**
 * Writes two position vectors per active edge directly into the provided
 * buffer. `componentsPerNode` describes how many floats to copy per endpoint
 * (commonly 4 for vec4 data). Returns the number of edges that would be
 * written; when `dstCapacityEdges` is too small, the required count is
 * returned and no writes occur.
 */
CX_WASM_EXPORT CXSize CXNetworkWriteActiveEdgeSegments(
	CXNetworkRef network,
	const float *positions,
	CXSize componentsPerNode,
	float *dstSegments,
	CXSize dstCapacityEdges
);
/**
 * Writes `componentsPerNode` values for each endpoint of active edges from the
 * provided node attribute buffer into a caller-managed destination. Values are
 * copied verbatim; the caller controls element width (`componentSizeBytes`)
 * and must ensure the typed views line up with the provided byte offsets.
 *
 * Returns the number of edges that would be written; when `dstCapacityEdges`
 * is too small, the required count is returned and no writes occur.
 */
CX_WASM_EXPORT CXSize CXNetworkWriteActiveEdgeNodeAttributes(
	CXNetworkRef network,
	const uint8_t *nodeAttributes,
	CXSize componentsPerNode,
	CXSize componentSizeBytes,
	uint8_t *dst,
	CXSize dstCapacityEdges
);
/**
 * Copies node attributes into an edge attribute buffer using the network's
 * topology. `endpointMode` controls which endpoint is copied: -1 = both,
 * 0 = source only, 1 = destination only. When copying a single endpoint and
 * `duplicateSingleEndpoint` is true, the chosen endpoint is written twice
 * sequentially (for double-width edge attributes).
 */
CX_WASM_EXPORT CXSize CXNetworkCopyNodeAttributesToEdgeAttributes(
	CXNetworkRef network,
	const uint8_t *nodeAttributes,
	CXSize nodeStrideBytes,
	uint8_t *edgeAttributes,
	CXSize edgeStrideBytes,
	int endpointMode,
	CXBool duplicateSingleEndpoint
);

// Node management
/**
 * Appends `count` new nodes to the network. When `outIndices` is non-null it
 * receives the indices assigned to the created nodes.
 */
CX_WASM_EXPORT CXBool CXNetworkAddNodes(CXNetworkRef network, CXSize count, CXIndex *outIndices);
/** Removes the supplied nodes, reclaiming their indices for future use. */
CX_WASM_EXPORT CXBool CXNetworkRemoveNodes(CXNetworkRef network, const CXIndex *indices, CXSize count);
/** Returns CXTrue if the given node index is currently active. */
CX_WASM_EXPORT CXBool CXNetworkIsNodeActive(CXNetworkRef network, CXIndex node);
/** Provides a pointer to the node activity bitmap in linear memory. */
CX_WASM_EXPORT const CXBool* CXNetworkNodeActivityBuffer(CXNetworkRef network);

// Edge management
/**
 * Inserts the provided edges, writing the new indices to `outIndices` when
 * supplied. Edges are expressed as contiguous (from,to) pairs.
 */
CX_WASM_EXPORT CXBool CXNetworkAddEdges(CXNetworkRef network, const CXEdge *edges, CXSize count, CXIndex *outIndices);
/** Removes the supplied edges from the network. */
CX_WASM_EXPORT CXBool CXNetworkRemoveEdges(CXNetworkRef network, const CXIndex *indices, CXSize count);
/** Returns CXTrue if the edge index is active. */
CX_WASM_EXPORT CXBool CXNetworkIsEdgeActive(CXNetworkRef network, CXIndex edge);
/** Provides a pointer to the edge activity bitmap. */
CX_WASM_EXPORT const CXBool* CXNetworkEdgeActivityBuffer(CXNetworkRef network);
/** Returns a pointer to the flattened edge buffer `[from, to, ...]`. */
CX_WASM_EXPORT CXEdge* CXNetworkEdgesBuffer(CXNetworkRef network);

// Network generators
/**
 * Creates a stochastic block model graph from block sizes and a flattened
 * block-to-block probability matrix.
 */
CX_WASM_EXPORT CXNetworkRef CXNetworkGenerateStochasticBlockModel(
	CXSize blockCount,
	const CXSize *blockSizes,
	const double *probabilities,
	CXBool directed,
	uint32_t seed
);
/** Creates a Barabasi-Albert preferential-attachment graph. */
CX_WASM_EXPORT CXNetworkRef CXNetworkGenerateBarabasiAlbert(CXSize nodeCount, CXSize edgesPerNewNode, CXSize initialCliqueSize, CXBool directed, uint32_t seed);
/** Creates a Watts-Strogatz small-world graph. */
CX_WASM_EXPORT CXNetworkRef CXNetworkGenerateWattsStrogatz(CXSize nodeCount, CXSize neighborLevel, double rewiringProbability, CXBool directed, uint32_t seed);
/** Creates a random geometric graph using random 2D positions and a radius cutoff. */
CX_WASM_EXPORT CXNetworkRef CXNetworkGenerateRandomGeometric(CXSize nodeCount, double radius, CXBool directed, uint32_t seed);
/** Creates a Waxman random graph using distance-weighted edge probabilities. */
CX_WASM_EXPORT CXNetworkRef CXNetworkGenerateWaxman(CXSize nodeCount, double alpha, double beta, CXBool directed, uint32_t seed);
/**
 * Creates a graph with the requested degree sequence using the configuration
 * model.
 */
CX_WASM_EXPORT CXNetworkRef CXNetworkGenerateConfigurationModel(
	CXSize nodeCount,
	const CXSize *degrees,
	CXBool directed,
	CXBool allowSelfLoops,
	CXBool allowMultiEdges,
	uint32_t seed
);
/** Creates a two-dimensional lattice graph. */
CX_WASM_EXPORT CXNetworkRef CXNetworkGenerateLattice2D(CXSize rows, CXSize columns, CXSize neighborLevel, CXBool periodic, CXBool directed);

// Adjacency access
/** Returns the outbound neighbor container for the given node. */
CX_WASM_EXPORT CXNeighborContainer* CXNetworkOutNeighbors(CXNetworkRef network, CXIndex node);
/** Returns the inbound neighbor container for the given node. */
CX_WASM_EXPORT CXNeighborContainer* CXNetworkInNeighbors(CXNetworkRef network, CXIndex node);
/**
 * Collects unique one-hop neighbors for one or more source nodes.
 *
 * - `sourceNodes` can contain any node ids; inactive/out-of-range entries are ignored.
 * - `direction` controls traversal for directed graphs (`out`, `in`, `both`).
 * - `includeSourceNodes` controls whether source nodes can appear in `outNodeSelector`.
 * - `outEdgeSelector` is optional; pass NULL to skip edge collection.
 */
CX_WASM_EXPORT CXBool CXNetworkCollectNeighbors(
	CXNetworkRef network,
	const CXIndex *sourceNodes,
	CXSize sourceCount,
	CXNeighborDirection direction,
	CXBool includeSourceNodes,
	CXNodeSelectorRef outNodeSelector,
	CXEdgeSelectorRef outEdgeSelector
);
/**
 * Collects neighbors at exactly the given concentric level (shortest-path hop distance).
 *
 * - `level == 0` refers to the source set itself.
 * - `includeSourceNodes` only affects whether level-0 source nodes are included.
 * - `outEdgeSelector` is optional; pass NULL to skip edge collection.
 */
CX_WASM_EXPORT CXBool CXNetworkCollectNeighborsAtLevel(
	CXNetworkRef network,
	const CXIndex *sourceNodes,
	CXSize sourceCount,
	CXNeighborDirection direction,
	CXSize level,
	CXBool includeSourceNodes,
	CXNodeSelectorRef outNodeSelector,
	CXEdgeSelectorRef outEdgeSelector
);
/**
 * Collects neighbors up to (and including) the given concentric level.
 *
 * - `maxLevel == 0` returns only the source set when `includeSourceNodes` is true.
 * - `outEdgeSelector` is optional; pass NULL to skip edge collection.
 */
CX_WASM_EXPORT CXBool CXNetworkCollectNeighborsUpToLevel(
	CXNetworkRef network,
	const CXIndex *sourceNodes,
	CXSize sourceCount,
	CXNeighborDirection direction,
	CXSize maxLevel,
	CXBool includeSourceNodes,
	CXNodeSelectorRef outNodeSelector,
	CXEdgeSelectorRef outEdgeSelector
);

// Attribute management
/** Declares a node attribute backing buffer. Dimension defaults to 1. */
CX_WASM_EXPORT CXBool CXNetworkDefineNodeAttribute(CXNetworkRef network, const CXString name, CXAttributeType type, CXSize dimension);
/** Declares an edge attribute backing buffer. */
CX_WASM_EXPORT CXBool CXNetworkDefineEdgeAttribute(CXNetworkRef network, const CXString name, CXAttributeType type, CXSize dimension);
/** Declares a network-level attribute backing buffer. */
CX_WASM_EXPORT CXBool CXNetworkDefineNetworkAttribute(CXNetworkRef network, const CXString name, CXAttributeType type, CXSize dimension);

/** Fetches a node attribute descriptor by name. */
CX_WASM_EXPORT CXAttributeRef CXNetworkGetNodeAttribute(CXNetworkRef network, const CXString name);
/** Fetches an edge attribute descriptor by name. */
CX_WASM_EXPORT CXAttributeRef CXNetworkGetEdgeAttribute(CXNetworkRef network, const CXString name);
/** Fetches a network attribute descriptor by name. */
CX_WASM_EXPORT CXAttributeRef CXNetworkGetNetworkAttribute(CXNetworkRef network, const CXString name);
/** Returns the number of node attributes currently defined on the network. */
CX_WASM_EXPORT CXSize CXNetworkNodeAttributeCount(CXNetworkRef network);
/** Returns the number of edge attributes currently defined on the network. */
CX_WASM_EXPORT CXSize CXNetworkEdgeAttributeCount(CXNetworkRef network);
/** Returns the number of network attributes currently defined on the network. */
CX_WASM_EXPORT CXSize CXNetworkNetworkAttributeCount(CXNetworkRef network);
/**
 * Returns the node attribute name at `index` in the internal dictionary iteration
 * order, or NULL when out of range.
 */
CX_WASM_EXPORT const CXString CXNetworkNodeAttributeNameAt(CXNetworkRef network, CXSize index);
/** Returns the edge attribute name at `index`, or NULL when out of range. */
CX_WASM_EXPORT const CXString CXNetworkEdgeAttributeNameAt(CXNetworkRef network, CXSize index);
/** Returns the network attribute name at `index`, or NULL when out of range. */
CX_WASM_EXPORT const CXString CXNetworkNetworkAttributeNameAt(CXNetworkRef network, CXSize index);

/** Returns the category dictionary for a categorical attribute, or NULL when unavailable. */
CX_EXTERN CXStringDictionaryRef CXNetworkGetAttributeCategoryDictionary(CXNetworkRef network, CXAttributeScope scope, const CXString name);
/** Returns how many category entries are defined for a categorical attribute. */
CX_WASM_EXPORT CXSize CXNetworkGetAttributeCategoryDictionaryCount(CXNetworkRef network, CXAttributeScope scope, const CXString name);
/** Copies category ids and labels into caller-provided arrays. */
CX_WASM_EXPORT CXBool CXNetworkGetAttributeCategoryDictionaryEntries(
	CXNetworkRef network,
	CXAttributeScope scope,
	const CXString name,
	int32_t *outIds,
	CXString *outLabels,
	CXSize capacity
);
/** Replaces or remaps the category dictionary for a categorical attribute. */
CX_WASM_EXPORT CXBool CXNetworkSetAttributeCategoryDictionary(
	CXNetworkRef network,
	CXAttributeScope scope,
	const CXString name,
	const CXString *labels,
	const int32_t *ids,
	CXSize count,
	CXBool remapExisting
);
/** Converts a string attribute into category ids using the requested sort policy. */
CX_WASM_EXPORT CXBool CXNetworkCategorizeAttribute(CXNetworkRef network, CXAttributeScope scope, const CXString name, CXCategorySortOrder sortOrder, const CXString missingLabel);
/** Converts category ids back to string labels for the named attribute. */
CX_WASM_EXPORT CXBool CXNetworkDecategorizeAttribute(CXNetworkRef network, CXAttributeScope scope, const CXString name, const CXString missingLabel);

// Multi-category attribute helpers.
/** Defines a multi-category attribute with optional per-entry weights. */
CX_WASM_EXPORT CXBool CXNetworkDefineMultiCategoryAttribute(CXNetworkRef network, CXAttributeScope scope, const CXString name, CXBool hasWeights);
/** Writes one entry of a multi-category attribute using category ids. */
CX_WASM_EXPORT CXBool CXNetworkSetMultiCategoryEntry(
	CXNetworkRef network,
	CXAttributeScope scope,
	const CXString name,
	CXIndex index,
	const uint32_t *ids,
	CXSize count,
	const float *weights
);
/** Writes one entry of a multi-category attribute using category labels. */
CX_WASM_EXPORT CXBool CXNetworkSetMultiCategoryEntryByLabels(
	CXNetworkRef network,
	CXAttributeScope scope,
	const CXString name,
	CXIndex index,
	const CXString *labels,
	CXSize count,
	const float *weights
);
/** Clears all category ids and weights for one multi-category entry. */
CX_WASM_EXPORT CXBool CXNetworkClearMultiCategoryEntry(CXNetworkRef network, CXAttributeScope scope, const CXString name, CXIndex index);
/** Replaces the packed offset/id/weight buffers for a multi-category attribute. */
CX_WASM_EXPORT CXBool CXNetworkSetMultiCategoryBuffers(
	CXNetworkRef network,
	CXAttributeScope scope,
	const CXString name,
	const uint32_t *offsets,
	CXSize offsetCount,
	const uint32_t *ids,
	CXSize idCount,
	const float *weights
);
/** Returns the [start,end) range for one entry inside the packed multi-category buffers. */
CX_WASM_EXPORT CXBool CXNetworkGetMultiCategoryEntryRange(
	CXNetworkRef network,
	CXAttributeScope scope,
	const CXString name,
	CXIndex index,
	CXSize *outStart,
	CXSize *outEnd
);
/** Returns the packed offsets buffer for a multi-category attribute. */
CX_WASM_EXPORT uint32_t* CXNetworkGetMultiCategoryOffsets(CXNetworkRef network, CXAttributeScope scope, const CXString name);
/** Returns the packed category id buffer for a multi-category attribute. */
CX_WASM_EXPORT uint32_t* CXNetworkGetMultiCategoryIds(CXNetworkRef network, CXAttributeScope scope, const CXString name);
/** Returns the packed weight buffer, or NULL when the attribute is unweighted. */
CX_WASM_EXPORT float* CXNetworkGetMultiCategoryWeights(CXNetworkRef network, CXAttributeScope scope, const CXString name);
/** Returns the number of offsets stored for a multi-category attribute. */
CX_WASM_EXPORT CXSize CXNetworkGetMultiCategoryOffsetCount(CXNetworkRef network, CXAttributeScope scope, const CXString name);
/** Returns the number of category entries stored for a multi-category attribute. */
CX_WASM_EXPORT CXSize CXNetworkGetMultiCategoryEntryCount(CXNetworkRef network, CXAttributeScope scope, const CXString name);
/** Returns CXTrue when the multi-category attribute stores per-entry weights. */
CX_WASM_EXPORT CXBool CXNetworkMultiCategoryHasWeights(CXNetworkRef network, CXAttributeScope scope, const CXString name);

/** Returns a pointer to the raw node attribute buffer for the named attribute. */
CX_WASM_EXPORT void* CXNetworkGetNodeAttributeBuffer(CXNetworkRef network, const CXString name);
/** Returns a pointer to the raw edge attribute buffer for the named attribute. */
CX_WASM_EXPORT void* CXNetworkGetEdgeAttributeBuffer(CXNetworkRef network, const CXString name);
/** Returns a pointer to the raw network attribute buffer for the named attribute. */
CX_WASM_EXPORT void* CXNetworkGetNetworkAttributeBuffer(CXNetworkRef network, const CXString name);

/** Returns the byte stride between consecutive entries of an attribute. */
CX_WASM_EXPORT CXSize CXAttributeStride(CXAttributeRef attribute);
/** Returns a pointer to the raw backing buffer for an attribute (or NULL when missing). */
CX_WASM_EXPORT void* CXAttributeData(CXAttributeRef attribute);

/**
 * Interpolates a float attribute buffer toward target values and bumps the
 * attribute version. Returns CXTrue when further interpolation steps are
 * recommended based on minDisplacementRatio.
 */
CX_WASM_EXPORT CXBool CXAttributeInterpolateFloatBuffer(
	CXAttributeRef attribute,
	const float *target,
	CXSize targetCount,
	float elapsedMs,
	float layoutElapsedMs,
	float smoothing,
	float minDisplacementRatio
);

/**
 * Compacts the network so that node and edge indices become contiguous starting
 * at zero and capacities shrink to match the number of active elements. When
 * `nodeOriginalIndexAttr` or `edgeOriginalIndexAttr` are provided, the function
 * records the previous indices in attributes of type
 * `CXUnsignedIntegerAttributeType`. Returns CXFalse on allocation failure or
 * when incompatible attributes are encountered.
 */
CX_WASM_EXPORT CXBool CXNetworkCompact(
	CXNetworkRef network,
	const CXString nodeOriginalIndexAttr,
	const CXString edgeOriginalIndexAttr
);

// Multiscale dimension measurements -----------------------------------------
/**
 * Measures node degree for every node index (inactive nodes receive 0).
 *
 * Output buffer length must be at least `CXNetworkNodeCapacity(network)`.
 */
CX_WASM_EXPORT CXBool CXNetworkMeasureDegree(
	CXNetworkRef network,
	CXNeighborDirection direction,
	float *outNodeDegree
);

/**
 * Measures node strength from an edge weight attribute (or unit weights when
 * `edgeWeightAttribute` is NULL/empty).
 *
 * Output buffer length must be at least `CXNetworkNodeCapacity(network)`.
 */
CX_WASM_EXPORT CXBool CXNetworkMeasureStrength(
	CXNetworkRef network,
	const CXString edgeWeightAttribute,
	CXNeighborDirection direction,
	CXStrengthMeasure measure,
	float *outNodeStrength
);

/**
 * Measures local clustering coefficients for all node indices.
 *
 * - `variant` selects the unweighted or weighted formulation.
 * - Weighted variants read `edgeWeightAttribute` (unit weights when omitted).
 *
 * Output buffer length must be at least `CXNetworkNodeCapacity(network)`.
 */
CX_WASM_EXPORT CXBool CXNetworkMeasureLocalClusteringCoefficient(
	CXNetworkRef network,
	const CXString edgeWeightAttribute,
	CXNeighborDirection direction,
	CXClusteringCoefficientVariant variant,
	float *outNodeCoefficient
);

/**
 * Runs power-iteration eigenvector centrality.
 *
 * - `initialNodeCentrality`, when non-null, must have one value per node
 *   capacity index and is used as the initial vector.
 * - `outNodeCentrality` must have one value per node capacity index.
 * - `executionMode` allows callers to force single-thread or parallel mode.
 */
CX_WASM_EXPORT CXBool CXNetworkMeasureEigenvectorCentrality(
	CXNetworkRef network,
	const CXString edgeWeightAttribute,
	CXNeighborDirection direction,
	CXMeasurementExecutionMode executionMode,
	CXSize maxIterations,
	double tolerance,
	const float *initialNodeCentrality,
	float *outNodeCentrality,
	double *outEigenvalue,
	double *outDelta,
	CXSize *outIterations,
	CXBool *outConverged
);

/**
 * Runs Brandes betweenness centrality (weighted when an edge weight attribute
 * is provided, unweighted otherwise).
 *
 * - `sourceNodes` can restrict the set of source nodes used by the algorithm.
 *   When NULL/empty, all active nodes are used.
 * - Set `accumulate` to CXTrue to add into `inOutNodeBetweenness` instead of
 *   clearing it first (useful for chunked stepping).
 * - Output buffer length must be at least `CXNetworkNodeCapacity(network)`.
 *
 * Returns the number of source nodes actually processed.
 */
CX_WASM_EXPORT CXSize CXNetworkMeasureBetweennessCentrality(
	CXNetworkRef network,
	const CXString edgeWeightAttribute,
	CXMeasurementExecutionMode executionMode,
	const CXIndex *sourceNodes,
	CXSize sourceCount,
	CXBool normalize,
	CXBool accumulate,
	float *inOutNodeBetweenness
);

/**
 * Measures node coreness (k-core index) for all node capacity indices.
 *
 * - Uses iterative peeling over the chosen degree policy (`direction`).
 * - For directed graphs:
 *   - `Out` uses outgoing degree.
 *   - `In` uses incoming degree.
 *   - `Both` uses incoming + outgoing degree.
 * - For undirected graphs, direction is normalized to undirected degree.
 *
 * Output buffer length must be at least `CXNetworkNodeCapacity(network)`.
 * Inactive nodes receive coreness 0.
 */
CX_WASM_EXPORT CXBool CXNetworkMeasureCoreness(
	CXNetworkRef network,
	CXNeighborDirection direction,
	CXMeasurementExecutionMode executionMode,
	uint32_t *outNodeCoreness,
	uint32_t *outMaxCore
);

// Incremental coreness (steppable) ------------------------------------------
typedef struct CXCorenessSession CXCorenessSession;
typedef CXCorenessSession* CXCorenessSessionRef;

typedef enum {
	CXCorenessPhaseInvalid = 0,
	CXCorenessPhaseInitialize = 1,
	CXCorenessPhasePeel = 2,
	CXCorenessPhaseDone = 3,
	CXCorenessPhaseFailed = 4
} CXCorenessPhase;

/** Creates a steppable coreness session. */
CX_WASM_EXPORT CXCorenessSessionRef CXCorenessSessionCreate(
	CXNetworkRef network,
	CXNeighborDirection direction,
	CXMeasurementExecutionMode executionMode
);
/** Releases all resources held by a coreness session. */
CX_WASM_EXPORT void CXCorenessSessionDestroy(CXCorenessSessionRef session);
/** Advances the session by at most `budget` peeled nodes (best effort). */
CX_WASM_EXPORT CXCorenessPhase CXCorenessSessionStep(
	CXCorenessSessionRef session,
	CXSize budget
);
/** Returns current progress metrics. Any output pointer may be NULL. */
CX_WASM_EXPORT void CXCorenessSessionGetProgress(
	CXCorenessSessionRef session,
	double *outProgressCurrent,
	double *outProgressTotal,
	CXCorenessPhase *outPhase,
	CXSize *outPeeledNodes,
	CXSize *outActiveNodes,
	uint32_t *outCurrentCore,
	uint32_t *outMaxCore
);
/**
 * Finalizes a completed session, copying per-node coreness values into
 * `outNodeCoreness` (length >= nodeCapacity).
 */
CX_WASM_EXPORT CXBool CXCorenessSessionFinalize(
	CXCorenessSessionRef session,
	uint32_t *outNodeCoreness,
	CXSize outNodeCorenessCount,
	uint32_t *outMaxCore
);

typedef enum {
	CXConnectedComponentsWeak = 0,
	CXConnectedComponentsStrong = 1
} CXConnectedComponentsMode;

/**
 * Measures connected components.
 *
 * - Weak mode treats directed edges as undirected (weakly-connected components).
 * - Strong mode computes strongly-connected components on directed graphs.
 *   Undirected graphs behave like weak mode.
 *
 * Component ids are written into `outNodeComponent` (length must be at least
 * `CXNetworkNodeCapacity(network)`). Inactive nodes receive id `0`.
 *
 * Returns the number of detected components.
 */
CX_WASM_EXPORT CXSize CXNetworkMeasureConnectedComponents(
	CXNetworkRef network,
	CXConnectedComponentsMode mode,
	uint32_t *outNodeComponent,
	uint32_t *outLargestComponentSize
);

// Incremental connected components (steppable) ------------------------------
typedef struct CXConnectedComponentsSession CXConnectedComponentsSession;
typedef CXConnectedComponentsSession* CXConnectedComponentsSessionRef;

typedef enum {
	CXConnectedComponentsPhaseInvalid = 0,
	CXConnectedComponentsPhaseScan = 1,     /* weak mode */
	CXConnectedComponentsPhaseTraverse = 2, /* weak mode */
	CXConnectedComponentsPhaseDone = 3,
	CXConnectedComponentsPhaseFailed = 4,
	CXConnectedComponentsPhaseForward = 5,  /* strong mode */
	CXConnectedComponentsPhaseReverse = 6   /* strong mode */
} CXConnectedComponentsPhase;

/** Creates a steppable connected-components session. */
CX_WASM_EXPORT CXConnectedComponentsSessionRef CXConnectedComponentsSessionCreate(
	CXNetworkRef network,
	CXConnectedComponentsMode mode
);
/** Releases all resources held by a connected-components session. */
CX_WASM_EXPORT void CXConnectedComponentsSessionDestroy(CXConnectedComponentsSessionRef session);
/** Advances the session by at most `budget` node-visits (best effort). */
CX_WASM_EXPORT CXConnectedComponentsPhase CXConnectedComponentsSessionStep(
	CXConnectedComponentsSessionRef session,
	CXSize budget
);
/** Returns current progress metrics. Any output pointer may be NULL. */
CX_WASM_EXPORT void CXConnectedComponentsSessionGetProgress(
	CXConnectedComponentsSessionRef session,
	double *outProgressCurrent,
	double *outProgressTotal,
	CXConnectedComponentsPhase *outPhase,
	CXSize *outVisitedNodes,
	CXSize *outActiveNodes,
	uint32_t *outComponentCount,
	uint32_t *outLargestComponentSize
);
/**
 * Finalizes a completed session, copying per-node component ids into
 * `outNodeComponent` (length >= nodeCapacity).
 */
CX_WASM_EXPORT CXBool CXConnectedComponentsSessionFinalize(
	CXConnectedComponentsSessionRef session,
	uint32_t *outNodeComponent,
	CXSize outNodeComponentCount,
	uint32_t *outComponentCount,
	uint32_t *outLargestComponentSize
);

// Multiscale dimension measurements -----------------------------------------
/**
 * Computes local multiscale capacity and dimension for a single node.
 *
 * - `maxLevel` controls the largest geodesic radius r evaluated.
 * - `method` and `order` select the derivative estimator (FW/BK/CE/LS).
 * - `outCapacity` and `outDimension`, when non-null, must point to buffers of
 *   length `maxLevel + 1`.
 *
 * Returns CXFalse when the node is invalid/inactive or on allocation failure.
 */
CX_WASM_EXPORT CXBool CXNetworkMeasureNodeDimension(
	CXNetworkRef network,
	CXIndex node,
	CXSize maxLevel,
	CXDimensionDifferenceMethod method,
	CXSize order,
	uint32_t *outCapacity,
	float *outDimension
);

/**
 * Computes global multiscale dimension statistics over a node set.
 *
 * - If `nodes` is NULL or `nodeCount` is 0, all active nodes are used.
 * - Invalid/inactive node ids in `nodes` are ignored.
 * - Output buffers, when non-null, must each have length `maxLevel + 1`.
 *
 * Returns the number of nodes actually measured.
 */
CX_WASM_EXPORT CXSize CXNetworkMeasureDimension(
	CXNetworkRef network,
	const CXIndex *nodes,
	CXSize nodeCount,
	CXSize maxLevel,
	CXDimensionDifferenceMethod method,
	CXSize order,
	float *outAverageCapacity,
	float *outGlobalDimension,
	float *outAverageNodeDimension,
	float *outNodeDimensionStddev
);

// Community detection --------------------------------------------------------
/**
 * Runs Leiden community detection optimizing (weighted) modularity.
 *
 * - For undirected graphs, uses the standard modularity objective.
 * - For directed graphs, uses the directed modularity formulation.
 * - `resolution` corresponds to the modularity resolution parameter (gamma).
 * - When `edgeWeightAttribute` is NULL/empty, every edge has weight 1.
 *
 * Writes the resulting community id into a node attribute (created when missing)
 * of type `CXUnsignedIntegerAttributeType` and dimension 1.
 *
 * Returns the number of detected communities, or 0 on failure.
 */
CX_WASM_EXPORT CXSize CXNetworkLeidenModularity(
	CXNetworkRef network,
	const CXString edgeWeightAttribute,
	double resolution,
	uint32_t seed,
	CXSize maxLevels,
	CXSize maxPasses,
	const CXString outNodeCommunityAttribute,
	double *outModularity
);

// Incremental Leiden (steppable) --------------------------------------------
typedef struct CXLeidenSession CXLeidenSession;
typedef CXLeidenSession* CXLeidenSessionRef;

typedef enum {
	CXLeidenPhaseInvalid = 0,
	CXLeidenPhaseBuildGraph = 1,
	CXLeidenPhaseCoarseMove = 2,
	CXLeidenPhaseRefineMove = 3,
	CXLeidenPhaseAggregate = 4,
	CXLeidenPhaseDone = 5,
	CXLeidenPhaseFailed = 6
} CXLeidenPhase;

/**
 * Creates a steppable Leiden session. The network topology and relevant
 * edge weight attribute must not change while the session is active.
 *
 * Returns NULL on failure.
 */
CX_WASM_EXPORT CXLeidenSessionRef CXLeidenSessionCreate(
	CXNetworkRef network,
	const CXString edgeWeightAttribute,
	double resolution,
	uint32_t seed,
	CXSize maxLevels,
	CXSize maxPasses
);

/** Releases all resources held by a Leiden session. */
CX_WASM_EXPORT void CXLeidenSessionDestroy(CXLeidenSessionRef session);

/**
 * Advances the session by at most `budget` node-visits (best effort).
 * Returns the current phase after stepping.
 */
CX_WASM_EXPORT CXLeidenPhase CXLeidenSessionStep(CXLeidenSessionRef session, CXSize budget);

	/**
	 * Returns current progress metrics. Any output pointer may be NULL.
	 * `outProgressCurrent` and `outProgressTotal` are best-effort and may change
	 * as the algorithm advances (i.e. the total may be revised).
	 */
	CX_WASM_EXPORT void CXLeidenSessionGetProgress(
		CXLeidenSessionRef session,
		double *outProgressCurrent,
		double *outProgressTotal,
		CXLeidenPhase *outPhase,
		CXSize *outLevel,
		CXSize *outMaxLevels,
		CXSize *outPass,
	CXSize *outMaxPasses,
	CXSize *outVisitedThisPass,
	CXSize *outNodeCount,
	uint32_t *outCommunityCount
);

/**
 * Finalizes a completed session, writing the resulting community ids into a
 * node attribute of type `CXUnsignedIntegerAttributeType` (dimension 1).
 *
 * Returns CXFalse if the session has not completed or on failure.
 */
CX_WASM_EXPORT CXBool CXLeidenSessionFinalize(
	CXLeidenSessionRef session,
	const CXString outNodeCommunityAttribute,
	double *outModularity,
	uint32_t *outCommunityCount
);

/** Removes a sparse node attribute and its storage. */
CX_WASM_EXPORT CXBool CXNetworkRemoveNodeAttribute(CXNetworkRef network, const CXString name);
/** Removes a sparse edge attribute and its storage. */
CX_WASM_EXPORT CXBool CXNetworkRemoveEdgeAttribute(CXNetworkRef network, const CXString name);
/** Removes a sparse network attribute and its storage. */
CX_WASM_EXPORT CXBool CXNetworkRemoveNetworkAttribute(CXNetworkRef network, const CXString name);
/** Returns the version counter for an attribute descriptor. */
CX_WASM_EXPORT uint64_t CXAttributeVersion(CXAttributeRef attribute);
/** Returns the node topology version (increments on topology edits and repacks). */
CX_WASM_EXPORT uint64_t CXNetworkNodeTopologyVersion(CXNetworkRef network);
/** Returns the edge topology version. */
CX_WASM_EXPORT uint64_t CXNetworkEdgeTopologyVersion(CXNetworkRef network);
/** Manually bumps a node attribute version and returns the new value. */
CX_WASM_EXPORT uint64_t CXNetworkBumpNodeAttributeVersion(CXNetworkRef network, const CXString name);
/** Manually bumps an edge attribute version and returns the new value. */
CX_WASM_EXPORT uint64_t CXNetworkBumpEdgeAttributeVersion(CXNetworkRef network, const CXString name);
/** Manually bumps a network attribute version and returns the new value. */
CX_WASM_EXPORT uint64_t CXNetworkBumpNetworkAttributeVersion(CXNetworkRef network, const CXString name);
/** Returns the min/max active node indices as [start,end). */
CX_WASM_EXPORT CXBool CXNetworkGetNodeValidRange(CXNetworkRef network, CXSize *start, CXSize *end);
/** Returns the min/max active edge indices as [start,end). */
CX_WASM_EXPORT CXBool CXNetworkGetEdgeValidRange(CXNetworkRef network, CXSize *start, CXSize *end);

/**
 * Builds an induced filtered subgraph from optional node/edge filters.
 *
 * - `nodeFilter` / `edgeFilter` may be NULL to indicate "all active".
 * - Node output is always active-only.
 * - Edge output is always active-only and induced by the resulting node set
 *   (edges with at least one endpoint outside `outNodeSelector` are removed).
 * - Output order follows native active index order.
 */
CX_WASM_EXPORT CXBool CXNetworkBuildFilteredSubgraph(
	CXNetworkRef network,
	CXNodeSelectorRef nodeFilter,
	CXEdgeSelectorRef edgeFilter,
	CXSize minComponentSize,
	CXNodeSelectorRef outNodeSelector,
	CXEdgeSelectorRef outEdgeSelector
);

// Selector utilities
/** Creates a selector object for nodes with an optional initial capacity. */
CX_WASM_EXPORT CXNodeSelectorRef CXNodeSelectorCreate(CXSize initialCapacity);
/** Releases all heap memory associated with a node selector. */
CX_WASM_EXPORT void CXNodeSelectorDestroy(CXNodeSelectorRef selector);
/** Clears all indices from a node selector without releasing its capacity. */
CX_WASM_EXPORT CXBool CXNodeSelectorClear(CXNodeSelectorRef selector);
/** Populates the selector with every active node. */
CX_WASM_EXPORT CXBool CXNodeSelectorFillAll(CXNodeSelectorRef selector, CXNetworkRef network);
/** Fills the selector with the provided node indices. */
CX_WASM_EXPORT CXBool CXNodeSelectorFillFromArray(CXNodeSelectorRef selector, const CXIndex *indices, CXSize count);
/** Removes invalid/inactive indices in-place from a node selector. */
CX_WASM_EXPORT CXBool CXNodeSelectorFilterActive(CXNodeSelectorRef selector, CXNetworkRef network);
/** Intersects a node selector in-place with another selector (active indices only). */
CX_WASM_EXPORT CXBool CXNodeSelectorIntersect(CXNodeSelectorRef selector, CXNodeSelectorRef other, CXNetworkRef network);
/** Returns a pointer to the selector's contiguous index data. */
CX_WASM_EXPORT CXIndex* CXNodeSelectorData(CXNodeSelectorRef selector);
/** Returns how many indices are currently stored in the selector. */
CX_WASM_EXPORT CXSize CXNodeSelectorCount(CXNodeSelectorRef selector);

/** Creates a selector object for edges. */
CX_WASM_EXPORT CXEdgeSelectorRef CXEdgeSelectorCreate(CXSize initialCapacity);
/** Releases all heap memory associated with an edge selector. */
CX_WASM_EXPORT void CXEdgeSelectorDestroy(CXEdgeSelectorRef selector);
/** Clears all indices from an edge selector without releasing its capacity. */
CX_WASM_EXPORT CXBool CXEdgeSelectorClear(CXEdgeSelectorRef selector);
/** Populates the selector with every active edge. */
CX_WASM_EXPORT CXBool CXEdgeSelectorFillAll(CXEdgeSelectorRef selector, CXNetworkRef network);
/** Fills the selector with the provided edge indices. */
CX_WASM_EXPORT CXBool CXEdgeSelectorFillFromArray(CXEdgeSelectorRef selector, const CXIndex *indices, CXSize count);
/** Removes invalid/inactive indices in-place from an edge selector. */
CX_WASM_EXPORT CXBool CXEdgeSelectorFilterActive(CXEdgeSelectorRef selector, CXNetworkRef network);
/** Intersects an edge selector in-place with another selector (active indices only). */
CX_WASM_EXPORT CXBool CXEdgeSelectorIntersect(CXEdgeSelectorRef selector, CXEdgeSelectorRef other, CXNetworkRef network);
/** Keeps only active edges whose endpoints are both present in `nodeSelector`. */
CX_WASM_EXPORT CXBool CXEdgeSelectorFilterByNodes(CXEdgeSelectorRef selector, CXNetworkRef network, CXNodeSelectorRef nodeSelector);
/** Returns a pointer to the selector's index data. */
CX_WASM_EXPORT CXIndex* CXEdgeSelectorData(CXEdgeSelectorRef selector);
/** Returns how many indices are currently stored in the selector. */
CX_WASM_EXPORT CXSize CXEdgeSelectorCount(CXEdgeSelectorRef selector);

#include "CXNetworkBXNet.h"
#include "CXNetworkGT.h"

#ifdef __cplusplus
} // extern "C"
#endif

#endif /* CXNetwork_CXNetwork_h */
