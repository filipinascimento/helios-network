// Incremental index of unordered endpoint pairs. A singleton costs one slot
// and one tag bit. Only parallel pairs acquire a sorted vector of edge IDs.
#include "CXEdgeLanes.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
	CXEdge key;
	CXIndex *ids;
	CXSize count, capacity;
	CXIndex next;
	CXBool queued;
} LaneGroup;

typedef struct {
	CXIndex *slots;             // Zero = empty. Other entries use one-based IDs.
	unsigned char *groupBits;
	CXSize size, used;
} PairTable;

typedef struct CXEdgeLaneIndex {
	PairTable table;
	unsigned mode;
	CXSize loopCount, loopGroups;
	LaneGroup *groups;
	CXSize groupCapacity, groupSlots, liveGroups;
	CXIndex freeHead, dirtyHead;
	// A dirty page contains 32 RG32UI texels. Only touched pages are visited.
	unsigned char *pageSeen;
	uint32_t *pages;
	CXSize pageCapacity, pageCount;
	CXBool fullUpload;
} LaneIndex;

static CXEdge pairKey(CXEdge edge) {
	if (edge.from > edge.to) return (CXEdge){ .from = edge.to, .to = edge.from };
	return edge;
}

static size_t pairHash(CXEdge key) {
	uint64_t h = ((uint64_t)key.from * UINT64_C(0x9e3779b97f4a7c15)) ^ key.to;
	h ^= h >> 33;
	h *= UINT64_C(0xff51afd7ed558ccd);
	h ^= h >> 33;
	return (size_t)h;
}

static int isGroup(const PairTable *table, size_t slot) {
	return (table->groupBits[slot >> 3] >> (slot & 7)) & 1;
}

static void put(PairTable *table, size_t slot, CXIndex entry, int group) {
	const unsigned char mask = (unsigned char)(1u << (slot & 7));
	table->slots[slot] = entry;
	if (group) table->groupBits[slot >> 3] |= mask;
	else table->groupBits[slot >> 3] &= (unsigned char)~mask;
}

static CXEdge slotKey(CXNetworkRef net, const PairTable *table, size_t slot) {
	const CXIndex id = table->slots[slot] - 1;
	return isGroup(table, slot) ? net->edgeLanes->groups[id].key : pairKey(net->edges[id]);
}

static size_t findSlot(CXNetworkRef net, const PairTable *table, CXEdge key) {
	size_t slot = pairHash(key) & (table->size - 1);
	while (table->slots[slot]) {
		const CXEdge stored = slotKey(net, table, slot);
		if (stored.from == key.from && stored.to == key.to) break;
		slot = (slot + 1) & (table->size - 1);
	}
	return slot;
}

static CXBool resizeTable(CXNetworkRef net, CXSize size) {
	PairTable *old = &net->edgeLanes->table;
	PairTable next = { .size = size, .used = old->used };
	next.slots = calloc(size, sizeof(*next.slots));
	next.groupBits = calloc(size / 8, 1);
	if (!next.slots || !next.groupBits) {
		free(next.slots); free(next.groupBits);
		return CXFalse;
	}
	for (size_t i = 0; i < old->size; i++) {
		if (!old->slots[i]) continue;
		const size_t slot = findSlot(net, &next, slotKey(net, old, i));
		put(&next, slot, old->slots[i], isGroup(old, i));
	}
	free(old->slots); free(old->groupBits);
	*old = next;
	return CXTrue;
}

// Backshift the short probe chain instead of accumulating tombstones on churn.
static void eraseSlot(CXNetworkRef net, size_t hole) {
	PairTable *table = &net->edgeLanes->table;
	const size_t mask = table->size - 1;
	for (size_t i = (hole + 1) & mask; table->slots[i]; i = (i + 1) & mask) {
		size_t home = pairHash(slotKey(net, table, i)) & mask;
		if (((hole - home) & mask) < ((i - home) & mask)) {
			put(table, hole, table->slots[i], isGroup(table, i));
			hole = i;
		}
	}
	put(table, hole, 0, 0);
	table->used--;
}

static void *growArray(void *data, CXSize *capacity, size_t stride) {
	if (*capacity > CXSizeMAX / 2) return NULL;
	CXSize next = *capacity ? *capacity * 2 : 4;
	if (next > SIZE_MAX / stride) return NULL;
	void *ptr = realloc(data, next * stride);
	if (ptr) *capacity = next;
	return ptr;
}

static void dirtyGroup(LaneIndex *index, CXIndex handle) {
	LaneGroup *g = &index->groups[handle - 1];
	if (g->queued) return;
	g->queued = CXTrue;
	g->next = index->dirtyHead;
	index->dirtyHead = handle;
}

static CXSize memberPosition(const LaneGroup *g, CXIndex id) {
	CXSize lo = 0, hi = g->count;
	while (lo < hi) {
		CXSize mid = lo + (hi - lo) / 2;
		if (g->ids[mid] < id) lo = mid + 1;
		else hi = mid;
	}
	return lo;
}

static void touch(LaneIndex *index, size_t texel) {
	if (index->fullUpload) return;
	size_t page = texel / 32;
	unsigned char mask = (unsigned char)(1u << (page & 7));
	if (!(index->pageSeen[page >> 3] & mask)) {
		index->pageSeen[page >> 3] |= mask;
		index->pages[index->pageCount++] = (uint32_t)page;
	}
}

static void writeLane(CXNetworkRef net, CXIndex id, float value) {
	if (!net->edgeLaneTailAllocated) return;
	float *lanes = (float *)(net->edges + net->edgeCapacity);
	if (lanes[id] == value) return;
	lanes[id] = value;
	touch(net->edgeLanes, net->edgeCapacity + id / 2);
}

CXBool CXEdgeLanesAdd(CXNetworkRef net, CXIndex id) {
	LaneIndex *index = net->edgeLanes;
	CXEdge key = pairKey(net->edges[id]);
	touch(index, id);
	const CXBool loop = key.from == key.to;
	if (!(index->mode & (loop ? 2u : 1u))) return CXTrue;
	PairTable *table = &index->table;
	size_t slot = findSlot(net, table, key);
	if (!table->slots[slot]) {
		if (table->used >= table->size - table->size / 4) {
			if (table->size > CXSizeMAX / 2 || !resizeTable(net, table->size * 2)) return CXFalse;
			slot = findSlot(net, table, key);
		}
		put(table, slot, id + 1, 0);
		table->used++;
		if (loop) index->loopCount++;
		return CXTrue;
	}
	CXIndex handle = table->slots[slot];
	if (!isGroup(table, slot)) {
		CXIndex *ids = malloc(4 * sizeof(*ids));
		if (!ids) return CXFalse;
		ids[0] = handle - 1;
		if (index->freeHead) {
			handle = index->freeHead;
			index->freeHead = index->groups[handle - 1].next;
		} else {
			if (index->groupSlots == index->groupCapacity) {
				LaneGroup *groups = growArray(index->groups, &index->groupCapacity, sizeof(*groups));
				if (!groups) { free(ids); return CXFalse; }
				index->groups = groups;
			}
			handle = ++index->groupSlots;
		}
		index->groups[handle - 1] = (LaneGroup){ .key = key, .ids = ids, .count = 1, .capacity = 4 };
		put(table, slot, handle, 1);
		index->liveGroups++;
		if (loop) index->loopGroups++;
	}
	LaneGroup *g = &index->groups[handle - 1];
	if (g->count == g->capacity) {
		CXIndex *ids = growArray(g->ids, &g->capacity, sizeof(*ids));
		if (!ids) return CXFalse;
		g->ids = ids;
	}
	CXSize pos = !g->count || g->ids[g->count - 1] < id ? g->count : memberPosition(g, id);
	memmove(g->ids + pos + 1, g->ids + pos, (g->count - pos) * sizeof(*g->ids));
	g->ids[pos] = id;
	g->count++;
	dirtyGroup(index, handle);
	if (loop) index->loopCount++;
	return CXTrue;
}

void CXEdgeLanesRemove(CXNetworkRef net, CXIndex id) {
	LaneIndex *index = net->edgeLanes;
	CXEdge key = pairKey(net->edges[id]);
	touch(index, id);
	const CXBool loop = key.from == key.to;
	if (!(index->mode & (loop ? 2u : 1u))) return;
	if (loop) index->loopCount--;
	size_t slot = findSlot(net, &index->table, key);
	if (!isGroup(&index->table, slot)) {
		eraseSlot(net, slot);
		return;
	}
	CXIndex handle = index->table.slots[slot];
	LaneGroup *g = &index->groups[handle - 1];
	CXSize pos = memberPosition(g, id);
	g->count--;
	memmove(g->ids + pos, g->ids + pos + 1, (g->count - pos) * sizeof(*g->ids));
	writeLane(net, id, 0);
	dirtyGroup(index, handle);
}

void CXEdgeLanesResized(CXNetworkRef net) {
	net->edgeLanes->fullUpload = CXTrue;
}

void CXNetworkReleaseEdgeLanes(CXNetworkRef net) {
	if (!net || !net->edgeLanes) return;
	LaneIndex *index = net->edgeLanes;
	for (CXSize i = 0; i < index->groupSlots; i++) free(index->groups[i].ids);
	free(index->groups); free(index->table.slots); free(index->table.groupBits);
	free(index->pageSeen); free(index->pages); free(index);
	net->edgeLanes = NULL;
	// The allocation may retain spare bytes until its next resize. A future
	// index must initialize those bytes before publishing its first lane tail.
	net->edgeLaneTailAllocated = CXFalse;
}

static CXBool buildIndex(CXNetworkRef net, unsigned mode) {
	LaneIndex *index = calloc(1, sizeof(*index));
	if (!index) return CXFalse;
	net->edgeLanes = index;
	index->mode = mode;
	index->fullUpload = CXTrue;
	CXSize size = 16;
	while ((mode & 1u) && size - size / 4 < net->edgeCount && size < 1024) size *= 2;
	if (!resizeTable(net, size)) return CXFalse;
	const CXIndex *ids = CXNetworkActiveEdgeIndices(net);
	if (net->edgeCount && !ids) return CXFalse;
	for (CXSize i = 0; i < net->edgeCount; i++) {
		if (!CXEdgeLanesAdd(net, ids[i])) return CXFalse;
	}
	return CXTrue;
}

int CXNetworkPrepareEdgeRoutes(CXNetworkRef net, unsigned mode) {
	if (!net) return -1;
	if (net->edgeLanes && net->edgeLanes->mode != mode) CXNetworkReleaseEdgeLanes(net);
	if (!net->edgeLanes && !buildIndex(net, mode)) {
		CXNetworkReleaseEdgeLanes(net);
		return -1;
	}
	LaneIndex *index = net->edgeLanes;
	while (index->dirtyHead) {
		CXIndex handle = index->dirtyHead;
		LaneGroup *g = &index->groups[handle - 1];
		if (g->count >= 2 && !net->edgeLaneTailAllocated) {
			size_t capacity = net->edgeCapacity;
			if (capacity > (SIZE_MAX - sizeof(float)) / (sizeof(CXEdge) + sizeof(float))) return -1;
			size_t bytes = (capacity + (capacity & 1)) * sizeof(float);
			CXEdge *storage = realloc(net->edges, capacity * sizeof(CXEdge) + bytes);
			if (!storage) return -1;
			net->edges = storage;
			memset(storage + capacity, 0, bytes);
			net->edgeLaneTailAllocated = CXTrue;
			index->fullUpload = CXTrue;
		}
		index->dirtyHead = g->next;
		g->queued = CXFalse;
		if (g->count < 2) {
			size_t slot = findSlot(net, &index->table, g->key);
			if (g->count) {
				writeLane(net, g->ids[0], 0);
				put(&index->table, slot, g->ids[0] + 1, 0);
			} else eraseSlot(net, slot);
			free(g->ids); g->ids = NULL;
			g->next = index->freeHead; index->freeHead = handle;
			index->liveGroups--;
			if (g->key.from == g->key.to) index->loopGroups--;
			continue;
		}
		if (g->key.from == g->key.to) {
			for (CXSize i = 0; i < g->count; i++) writeLane(net, g->ids[i], (float)i);
			continue;
		}
		CXSize forward = 0, f = 0, r = 0;
		for (CXSize i = 0; i < g->count; i++) forward += net->edges[g->ids[i]].from == g->key.from;
		const CXSize reverse = g->count - forward;
		for (CXSize i = 0; i < g->count; i++) {
			CXIndex id = g->ids[i];
			float lane = forward && reverse
				? (net->edges[id].from == g->key.from ? (float)++f / forward : (float)++r / reverse)
				: 2.f * (float)i / (float)(g->count - 1) - 1.f;
			writeLane(net, id, lane);
		}
	}
	return (index->liveGroups > index->loopGroups ? 1 : 0)
		| (index->loopGroups ? 2 : 0) | (index->loopCount ? 4 : 0);
}

int CXNetworkPrepareEdgeLanes(CXNetworkRef net) {
	return CXNetworkPrepareEdgeRoutes(net, 1);
}

// Snapshot readers borrow this journal before acknowledging it. A full
// snapshot is required when capacity or the layout of the lane tail changes.
int CXNetworkEdgeLanePageCount(CXNetworkRef net) {
	return !net || !net->edgeLanes || net->edgeLanes->fullUpload ? -1 : (int)net->edgeLanes->pageCount;
}
const uint32_t *CXNetworkEdgeLanePages(CXNetworkRef net) {
	return net && net->edgeLanes ? net->edgeLanes->pages : NULL;
}

CXBool CXNetworkAcknowledgeEdgeLanes(CXNetworkRef net) {
	if (!net || !net->edgeLanes) return CXFalse;
	LaneIndex *index = net->edgeLanes;
	size_t texels = net->edgeCapacity + (net->edgeCapacity + 1ULL) / 2;
	size_t pages = (texels + 31) / 32;
	if (index->pageCapacity < pages) {
		unsigned char *seen = calloc((pages + 7) / 8, 1);
		uint32_t *ids = calloc(pages, sizeof(*ids));
		if (!seen || !ids) { free(seen); free(ids); return CXFalse; }
		free(index->pageSeen); free(index->pages);
		index->pageSeen = seen; index->pages = ids; index->pageCapacity = pages;
	} else {
		for (CXSize i = 0; i < index->pageCount; i++) index->pageSeen[index->pages[i] >> 3] = 0;
	}
	index->pageCount = 0;
	index->fullUpload = CXFalse;
	return CXTrue;
}
