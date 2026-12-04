import { expect, test } from 'vitest';
import HeliosNetwork, { AttributeType } from '../src/helios-network.js';

function neighborsAt(packed, id, values = packed.neighbors) {
	const start = packed.neighborStarts[id];
	return Array.from(values.subarray(start, start + packed.neighborCounts[id]));
}

test.each([false, true])('packed topology preserves the selected edge order (directed=%s)', async (directed) => {
	const net = await HeliosNetwork.create({ directed, initialNodes: 5, initialEdges: 0 });
	try {
		const [first, duplicate, loop, incoming, outside] = net.addEdges([
			[0, 1], [0, 1], [0, 0], [2, 0], [0, 4],
		]);
		net.removeNodes([3]);
		net.promoteActiveEdgesToRenderEnd([first]);
		const full = net.__heliosPrepareForceTopology({ includeEdgeIds: true });
		expect(net.__heliosPrepareForceTopology({ includeEdgeIds: true })).toBe(full);
		net.withBufferAccess(() => {
			const packed = net.__heliosGetForceTopology(full);
			expect(packed.neighbors.buffer).toBe(net.module.HEAPU32.buffer);
			expect(Array.from(packed.activeMask.subarray(0, 5))).toEqual([1, 1, 1, 0, 1]);
			expect(neighborsAt(packed, 0)).toEqual([1, 2, 4, 1]);
			expect(neighborsAt(packed, 0, packed.neighborEdges)).toEqual([duplicate, incoming, outside, first]);
			expect(neighborsAt(packed, 1)).toEqual([0, 0]);
			expect(neighborsAt(packed, 2)).toEqual([0]);
			expect(neighborsAt(packed, 3)).toEqual([]);
		});

		const nodes = net.createNodeSelector([2, 0, 1]);
		const edges = net.createEdgeSelector([outside, incoming, loop, first, duplicate]);
		const options = { nodeSelector: nodes, edgeSelector: edges, includeEdgeIds: true };
		try {
			let subset = net.__heliosPrepareForceTopology({ ...options, selectionVersion: 1 });
			expect(net.__heliosPrepareForceTopology({ ...options, selectionVersion: 1 })).toBe(subset);
			net.withBufferAccess(() => {
				const packed = net.__heliosGetForceTopology(subset);
				expect(neighborsAt(packed, 0)).toEqual([2, 1, 1]);
				expect(neighborsAt(packed, 0, packed.neighborEdges)).toEqual([incoming, first, duplicate]);
				expect(() => net.__heliosGetForceTopology(full)).toThrow(/Stale/);
			});
			edges.fillFromArray(net, [first, duplicate, incoming]);
			subset = net.__heliosPrepareForceTopology({ ...options, selectionVersion: 2 });
			net.withBufferAccess(() => expect(neighborsAt(net.__heliosGetForceTopology(subset), 0)).toEqual([1, 1, 2]));

			edges.fillFromArray(net, []);
			expect(net.__heliosPrepareForceTopology(options).neighborLength).toBe(0);
			nodes.fillFromArray(net, []);
			edges.fillFromArray(net, [first, duplicate]);
			const empty = net.__heliosPrepareForceTopology(options);
			net.withBufferAccess(() => {
				const packed = net.__heliosGetForceTopology(empty);
				expect(packed.neighborLength).toBe(0);
				expect(packed.activeMask.every((flag) => flag === 0)).toBe(true);
			});
		} finally {
			nodes.dispose();
			edges.dispose();
		}

		net.removeEdges([duplicate]);
		expect(net.addEdges([[0, 2]])[0]).toBe(duplicate);
		const edited = net.__heliosPrepareForceTopology({ includeEdgeIds: true });
		net.withBufferAccess(() => {
			const packed = net.__heliosGetForceTopology(edited);
			expect(neighborsAt(packed, 0, packed.neighborEdges)).toEqual([first, duplicate, incoming, outside]);
			expect(neighborsAt(packed, 0)).toEqual([1, 2, 2, 4]);
		});
		expect(net.addNodes(1)[0]).toBe(3);
		net.addEdges([[3, 0]]);
		const reused = net.__heliosPrepareForceTopology();
		net.withBufferAccess(() => {
			const packed = net.__heliosGetForceTopology(reused);
			expect(packed.activeMask[3]).toBe(1);
			expect(neighborsAt(packed, 3)).toEqual([0]);
		});
	} finally {
		net.dispose();
	}
});

test('UMAP packing applies the epoch threshold and tracks scalar attributes across heap growth', async () => {
	const net = await HeliosNetwork.create({ initialNodes: 5 });
	try {
		net.addEdges([[0, 1], [0, 2], [0, 3], [1, 2], [2, 4], [0, 0]]);
		net.defineEdgeAttribute('weight', AttributeType.Double);
		net.defineNodeAttribute('mass', AttributeType.Float);
		net.withBufferAccess(() => {
			net.getEdgeAttributeBuffer('weight').view.set([8, 2, 1, -3, Infinity, 32]);
			net.getNodeAttributeBuffer('mass').view.set([3, -1, 2.5, NaN, Infinity]);
		});
		const options = { umapEpochs: 4, edgeWeightAttribute: 'weight' };
		const derived = net.__heliosPrepareForceTopology(options);
		expect(() => net.__heliosGetForceTopology(derived)).toThrow(/outside buffer access/);
		net.withBufferAccess(() => {
			expect(() => net.__heliosPrepareForceTopology(options)).toThrow(/during buffer access/);
			const packed = net.__heliosGetForceTopology(derived);
			expect(neighborsAt(packed, 0)).toEqual([1, 2]);
			expect(neighborsAt(packed, 0, packed.neighborWeights)).toEqual([1, 0.25]);
			expect(Array.from(packed.nodeMass.subarray(0, 5))).toEqual([10, 8, 2, 0, 0]);
		});

		const before = net.module.HEAPU8.buffer;
		const allocated = net.module._malloc(before.byteLength);
		try {
			expect(net.module.HEAPU8.buffer).not.toBe(before);
			expect(net.__heliosPrepareForceTopology(options)).toBe(derived);
			net.withBufferAccess(() => {
				const packed = net.__heliosGetForceTopology(derived);
				expect(packed.umapScalars.buffer).toBe(net.module.HEAPU8.buffer);
				expect(neighborsAt(packed, 0)).toEqual([1, 2]);
			});
		} finally {
			net.module._free(allocated);
		}

		const explicit = net.__heliosPrepareForceTopology({ ...options, nodeMassAttribute: 'mass' });
		net.withBufferAccess(() => {
			const packed = net.__heliosGetForceTopology(explicit);
			expect(Array.from(packed.nodeMass.subarray(0, 5))).toEqual([3, 0, 2.5, 0, 0]);
			const mass = net.getNodeAttributeBuffer('mass');
			mass.view[0] = 5;
			mass.bumpVersion();
		});
		const changedMass = net.__heliosPrepareForceTopology({ ...options, nodeMassAttribute: 'mass' });
		expect(changedMass).not.toBe(explicit);
		net.withBufferAccess(() => {
			expect(net.__heliosGetForceTopology(changedMass).nodeMass[0]).toBe(5);
			const weights = net.getEdgeAttributeBuffer('weight');
			weights.view[2] = 4;
			weights.bumpVersion();
		});
		const edited = net.__heliosPrepareForceTopology(options);
		net.withBufferAccess(() => {
			const packed = net.__heliosGetForceTopology(edited);
			expect(neighborsAt(packed, 0)).toEqual([1, 2, 3]);
			expect(neighborsAt(packed, 0, packed.neighborWeights)).toEqual([1, 0.25, 0.5]);
		});
	} finally {
		net.dispose();
	}
});

test('GPU topology columns stay contiguous with exact empty ranges before and after occupied nodes', async () => {
	const net = await HeliosNetwork.create({ initialNodes: 8 });
	try {
		const edges = net.addEdges([[1, 4], [4, 6], [4, 1]]);
		for (const count of [3, 0]) {
			if (!count) net.removeEdges(edges);
			const prepared = net.__heliosPrepareForceTopology();
			net.withBufferAccess(() => {
				const { activeMask, neighborStarts, neighborCounts, neighbors } = net.__heliosGetForceTopology(prepared);
				expect(neighborStarts.byteOffset).toBe(activeMask.byteOffset + activeMask.byteLength);
				expect(neighborCounts.byteOffset).toBe(neighborStarts.byteOffset + neighborStarts.byteLength);
				let offset = 0;
				for (let i = 0; i < activeMask.length; i++) {
					expect(neighborStarts[i]).toBe(offset);
					offset += neighborCounts[i];
				}
				expect(offset).toBe(count * 2);
				expect(Array.from(neighbors)).toEqual(count ? [4, 4, 1, 6, 1, 4] : []);
			});
		}
	} finally {
		net.dispose();
	}
});
