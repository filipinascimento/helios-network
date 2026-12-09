# Versioning

- Sparse attributes expose versions through `get*AttributeVersion(...)` and the
  wrappers returned by `get*AttributeBuffer(...)`.
- Topology changes update `nodeTopologyVersion` / `edgeTopologyVersion`.
- `nodeIndices` / `edgeIndices` carry the matching topology version on the
  returned `Uint32Array` via a `version` property.

Use version comparisons for change detection. If you mutate WASM-backed buffers
directly, call the relevant `bump*AttributeVersion(...)` helper afterward.

Batch membership checks (`hasNodeIndices` and `hasEdgeIndices`) borrow the current WASM activity buffer for one synchronous call. Their boolean array follows the input order and stays valid after heap growth. The network reacquires the activity view for each query.

## Packed GPU force topology

Helios Web can prepare force adjacency through internal integration methods on
the network. The pack uses the graph's ordered active edge buffer, or the given
native edge selector, to visit links in the same order as the JavaScript force
builder. It treats each edge as bidirectional for force computation, keeps
parallel edges, and skips self-loops or edges outside the active node selection.
The adjacency and active mask use original sparse node IDs. Active IDs remain in
the existing active index buffer or selector.

Preparation may allocate. Call `__heliosPrepareForceTopology(options)` before
entering `withBufferAccess`, then call `__heliosGetForceTopology(prepared)` and
consume the views inside the callback. Always obtain fresh views in a new
session because another network using the same module can grow the shared WASM
heap. A subsequent successful preparation can replace the pack. The network
owns one pack and frees it on disposal.

The cache considers topology, native active index order, selector identity and
selection revision, and any weight or mass attributes used by UMAP. Supplied
selectors are treated as mutable. Callers that supply an explicit revision can
reuse the pack by keeping that revision current. Callers that write an attribute
through its view must bump the attribute version after their edits.

## Parallel edges and self-loops

Helios Web 0.12 uses an optional endpoint-pair index to draw multiple edges
between the same nodes. Each edge keeps its original network ID. Insert and
remove edges through the usual network methods. The native core updates the
affected pairs and reports changed endpoint pages to the renderer. Repeated
self-loops can be indexed separately, so enabling loop rendering does not
require enabling parallel-edge routing. Applications configure both through
Helios Web and continue to serialize ordinary graph endpoints.
