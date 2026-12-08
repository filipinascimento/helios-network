import { expect, test } from 'vitest';
import HeliosNetwork from '../src/helios-network.js';

test('parallel lanes follow sparse IDs across promotions, ID reuse, growth and removal', async () => {
	const net = await HeliosNetwork.create({ directed: true, initialNodes: 5, initialEdges: 0 });
	try {
		const [a, b, c, self, single] = net.addEdges([[0, 1], [0, 1], [1, 0], [2, 2], [2, 3]]);
		const read = () => {
			const capacity = net.__heliosPrepareEdgeLanes();
			return net.withBufferAccess(() => {
				const endpoints = net.edgesView, routed = net.__heliosRoutedEndpoints;
				expect(routed.byteOffset).toBe(endpoints.byteOffset);
				expect(routed.buffer).toBe(endpoints.buffer);
				const lanes = new Float32Array(routed.buffer, routed.byteOffset + capacity * 8, capacity);
				return [a, b, c, self, single].map(id => lanes[id]);
			});
		};
		expect(read()).toEqual([0.5, 1, 1, 0, 0]);
		net.promoteActiveEdgesToRenderEnd([a]);
		expect(read()).toEqual([0.5, 1, 1, 0, 0]);
		net.addEdges(Array.from({ length: 400 }, () => [4, 4]));
		expect(read()).toEqual([0.5, 1, 1, 0, 0]);
		net.removeEdges([c]);
		expect(net.addEdges([[0, 4]])[0]).toBe(c);
		expect(read()).toEqual([-1, 1, 0, 0, 0]);
		net.removeEdges([b]);
		expect(net.__heliosPrepareEdgeLanes()).toBe(0);
	} finally { net.dispose(); }
});

for (const directed of [true, false]) {
	test(`incremental lanes and upload pages match a fresh grouping after mixed edits (directed=${directed})`, async () => {
		const net = await HeliosNetwork.create({ directed, initialNodes: 128, initialEdges: 64 });
		let seed = 9137;
		const random = n => ((seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) % n);
		let previous = null;
		const check = () => {
			const cap = net.__heliosPrepareEdgeLanes();
			const snapshot = net.__heliosEdgeLaneSnapshot;
			net.withBufferAccess(() => {
				const pairs = net.edgesView;
				const packed = cap ? net.__heliosRoutedEndpoints : pairs;
				const groups = new Map();
				for (const id of net.edgeIndices) {
					const a = pairs[id * 2], b = pairs[id * 2 + 1];
					if (a === b) continue;
					const key = [Math.min(a, b), Math.max(a, b)].join(',');
					if (!groups.has(key)) groups.set(key, []);
					groups.get(key).push(id);
				}
				const expected = new Float32Array(net.edgeCapacity);
				let parallel = false;
				for (const members of groups.values()) {
					if (members.length < 2) continue;
					parallel = true;
					members.sort((a, b) => a - b);
					const directions = members.map(id => pairs[id * 2] < pairs[id * 2 + 1]);
					const forward = directions.filter(Boolean).length, reverse = members.length - forward;
					let f = 0, r = 0;
					members.forEach((id, i) => {
						expected[id] = forward && reverse ? (directions[i] ? ++f / forward : ++r / reverse) : 2 * i / (members.length - 1) - 1;
					});
				}
				expect(Boolean(cap)).toBe(parallel);
				if (cap) {
					const actual = new Float32Array(packed.buffer, packed.byteOffset + cap * 8, cap);
					for (let i = 0; i < cap; i++) {
						if (Math.abs(actual[i] - expected[i]) > 1e-6) throw Error(`lane ${i}: ${actual[i]} versus ${expected[i]}`);
					}
				}
				// A renderer applying only the reported changes must obtain every byte.
				if (previous && snapshot.change) {
					for (const { start, count } of snapshot.change.ranges) {
						previous.set(packed.subarray(start * 2, (start + count) * 2), start * 2);
					}
					expect(previous).toEqual(packed);
				}
				previous = packed.slice();
			}, { edgeIndices: true });
		};
		try {
			net.addEdges(Array.from({ length: 350 }, (_, i) => [i % 128, (i * 17 + 1) % 128]));
			check();
			for (let batch = 0; batch < 100; batch++) {
				for (let j = 0; j < 6; j++) {
					const a = random(64), b = random(64);
					const ids = net.withBufferAccess(() => net.edgeIndices.slice(), { edgeIndices: true });
					if (ids.length && j % 2) net.removeEdges([ids[random(ids.length)]]);
					else net.addEdges([[a,b], [b,a], [a,b], [a,a]]);
				}
				if (batch % 10 === 0) {
					const node = random(64);
					net.removeNodes([node]);
					expect(net.addNodes(1)[0]).toBe(node);
				}
				check();
			}
			const count = net.edgeCount;
			expect(() => net.addEdges([[0, 1], [0, 99999]])).toThrow();
			expect(net.edgeCount).toBe(count);
			check();
			net.compact();
			check();
			net.__heliosReleaseEdgeLanes();
			expect(net.__heliosEdgeLaneSnapshot).toBeNull();
			net.addEdges([[1, 0], [0, 1]]);
			check();
		} finally { net.dispose(); }
	});
}

test('one shared routing index survives until the final consumer releases it', async () => {
	const net = await HeliosNetwork.create({ initialNodes: 3, initialEdges: 1024 });
	try {
		const a = {}, b = {};
		expect(net.__heliosPrepareEdgeLanes(a)).toBe(0);
		net.__heliosPrepareEdgeLanes(b);
		net.__heliosReleaseEdgeLanes(a);
		const [first, second] = net.addEdges([[0, 1], [1, 0]]);
		expect(net.__heliosPrepareEdgeLanes(b)).toBeGreaterThan(0);
		net.removeEdges([first, second]);
		net.addEdges([[0, 1], [0, 1]]);
		net.__heliosPrepareEdgeLanes(b);
		expect(net.__heliosEdgeLaneSnapshot.change.ranges.length).toBeLessThanOrEqual(2);
		net.__heliosReleaseEdgeLanes(b);
		expect(net.__heliosEdgeLaneSnapshot).toBeNull();
	} finally { net.dispose(); }
});

test('loop-only and parallel views share ranks across edits and policy changes', async () => {
	const net = await HeliosNetwork.create({ directed: true, initialNodes: 4 });
	const loopView = {}, parallelView = {};
	const prepare = () => {
		net.__heliosPrepareEdgeLanes(loopView, false, true);
		return net.__heliosEdgeLaneSnapshot;
	};
	const lane = id => net.withBufferAccess(() => {
		const packed = net.__heliosRoutedEndpoints;
		return new Float32Array(packed.buffer, packed.byteOffset + net.edgeCapacity * 8)[id];
	});
	try {
		const [a,b] = net.addEdges([[0,1], [1,0]]);
		expect(prepare()).toMatchObject({ mode: 2, capacity: 0, hasLoops: false });
		const [first] = net.addEdges([[0,0]]);
		expect(prepare()).toMatchObject({ capacity: 0, hasLoops: true, repeatedLoops: false });
		const [second, third] = net.addEdges([[0,0], [0,0]]);
		expect(prepare()).toMatchObject({ repeatedLoops: true, parallel: false });
		expect([a,b,first,second,third].map(lane)).toEqual([0,0,0,1,2]);
		net.__heliosPrepareEdgeLanes(parallelView, true, false);
		expect(prepare()).toMatchObject({ mode: 3, parallel: true, repeatedLoops: true });
		expect([a,b,first,second,third].map(lane)).toEqual([1,1,0,1,2]);
		net.removeEdges([second]);
		expect(net.addEdges([[2,2]])[0]).toBe(second);
		net.addEdges(Array.from({length: 300}, () => [2,3]));
		expect(() => net.addEdges([[0,0], [0,99999]])).toThrow();
		prepare();
		expect([first,second,third].map(lane)).toEqual([0,0,1]);
		net.__heliosReleaseEdgeLanes(parallelView);
		expect(prepare()).toMatchObject({ mode: 2, parallel: false, repeatedLoops: true });
		net.removeNodes([0]);
		net.compact();
		expect(prepare()).toMatchObject({ capacity: 0, hasLoops: true, repeatedLoops: false });
		net.__heliosReleaseEdgeLanes(loopView);
		expect(net.__heliosEdgeLaneSnapshot).toBeNull();
	} finally { net.dispose(); }
});
