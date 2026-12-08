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
