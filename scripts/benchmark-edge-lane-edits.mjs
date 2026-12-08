// Run after npm run build. Optionally pass another built checkout's JS entry.
import assert from 'node:assert/strict';
import { resolve } from 'node:path';
import { pathToFileURL } from 'node:url';

const source = process.argv[2] ? pathToFileURL(resolve(process.argv[2])) : new URL('../dist/helios-network.inline.js', import.meta.url);
const { default: Network } = await import(source);
const median = samples => samples.sort((a,b) => a-b)[Math.floor(samples.length / 2)];
for (const edgeCount of [25000, 250000, 1000000]) {
	const nodeCount = edgeCount / 5;
	const net = await Network.create({ directed: true, initialNodes: nodeCount, initialEdges: edgeCount + 4096 });
	try {
		// A ring lattice with one high-degree hub and a known reciprocal group.
		const pairs = new Uint32Array(edgeCount * 2);
		for (let i = 0; i < edgeCount; i++) {
			const node = i % nodeCount;
			pairs[2*i] = i < nodeCount ? 0 : node;
			pairs[2*i+1] = i < nodeCount ? node : (node + Math.floor(i/nodeCount)) % nodeCount;
		}
		net.addEdges(pairs);
		let start = performance.now();
		net.__heliosPrepareEdgeLanes();
		const firstBuildMs = performance.now() - start;
		const timings = {};
		for (const batch of [1, 64]) {
			const add = [], remove = [], prepare = [];
			for (let rep = 0; rep < 10; rep++) {
				// Reciprocal edges distributed around the hub.
				const edits = Array.from({ length: batch }, (_, i) => [1 + ((rep * 71 + i * 997) % (nodeCount - 1)), 0]);
				start = performance.now();
				const ids = net.addEdges(edits);
				const inserted = performance.now();
				const capacity = net.__heliosPrepareEdgeLanes();
				const ready = performance.now();
				net.withBufferAccess(() => {
					const view = net.__heliosRoutedEndpoints;
					const lanes = new Float32Array(view.buffer, view.byteOffset + capacity * 8, capacity);
					for (const id of ids) assert.ok(lanes[id] > 0);
				});
				add.push(ready - start);
				prepare.push(ready - inserted);
				start = performance.now();
				net.removeEdges(ids);
				const removed = performance.now();
				net.__heliosPrepareEdgeLanes();
				const finished = performance.now();
				remove.push(finished - start); prepare.push(finished - removed);
			}
			timings[batch] = { insertAndPrepareMs: median(add), removeAndPrepareMs: median(remove), prepareMs: median(prepare) };
		}
		// Also edit the expensive direction of the hub and one very large parallel group.
		const hubRemoves = [], groupEdits = [];
		for (let rep = 0; rep < 10; rep++) {
			const ids = net.addEdges([[0, 1 + rep]]);
			net.__heliosPrepareEdgeLanes();
			start = performance.now();
			net.removeEdges(ids);
			net.__heliosPrepareEdgeLanes();
			hubRemoves.push(performance.now() - start);
		}
		const bundle = new Uint32Array(2 * 16384);
		for (let i = 0; i < bundle.length; i += 2) { bundle[i] = 7; bundle[i + 1] = 42; }
		net.addEdges(bundle);
		net.__heliosPrepareEdgeLanes();
		for (let rep = 0; rep < 10; rep++) {
			start = performance.now();
			const ids = net.addEdges([[42, 7]]);
			net.__heliosPrepareEdgeLanes();
			groupEdits.push(performance.now() - start);
			net.removeEdges(ids);
			net.__heliosPrepareEdgeLanes();
		}
		console.log(JSON.stringify({ nodes: nodeCount, edges: edgeCount, firstBuildMs, median: timings,
			removeOutgoingHubMs: median(hubRemoves), insertInto16384EdgeGroupMs: median(groupEdits) }));
	} finally { net.dispose(); }
}
