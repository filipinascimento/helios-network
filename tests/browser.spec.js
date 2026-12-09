// tests/browser.spec.js
import { test, expect } from '@playwright/test';
import { mkdtemp, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { build } from 'vite';

const BASE_URL = process.env.BASE_URL || 'http://localhost:4173';
const EXAMPLE_BASE = '/docs/examples/browser';

test('the packaged ESM entry completes a worker session in Node and the browser', async ({ page }) => {
	test.setTimeout(60_000);
	const packageDir = await mkdtemp(path.join(tmpdir(), 'helios-network-package-'));
	try {
		await writeFile(path.join(packageDir, 'package.json'), '{"type":"module"}');
		const dist = path.join(packageDir, 'dist');
		await build({ publicDir: false, logLevel: 'silent', build: { outDir: dist } });

		const { default: NodeHeliosNetwork } = await import(pathToFileURL(path.join(dist, 'helios-network.js')).href);
		const nodeNetwork = await NodeHeliosNetwork.create({ initialNodes: 3 });
		try {
			nodeNetwork.addEdges([[0, 1], [1, 2]]);
			const nodeResult = await nodeNetwork.createLeidenSession({ seed: 1 }).runWorker();
			expect(nodeResult.communityCount).toBeGreaterThan(0);
		} finally {
			nodeNetwork.dispose();
		}

		const base = '/packaged-network/';
		await page.route(`${BASE_URL}${base}**`, async (route) => {
			const file = new URL(route.request().url()).pathname.slice(base.length);
			if (!file) return route.fulfill({ contentType: 'text/html', body: '<!doctype html>' });
			return route.fulfill({ path: path.join(dist, file) });
		});
		await page.goto(`${BASE_URL}${base}`);
		const workerCreated = page.waitForEvent('worker');
		const browserResult = await page.evaluate(async (entry) => {
			const { default: HeliosNetwork } = await import(entry);
			const network = await HeliosNetwork.create({ initialNodes: 3 });
			try {
				network.addEdges([[0, 1], [1, 2]]);
				return await network.createLeidenSession({ seed: 1 }).runWorker();
			} finally {
				network.dispose();
			}
		}, `${base}helios-network.js`);
		expect((await workerCreated).url()).toContain('/workers/HeliosSessionWorker.browser.js');
		expect(browserResult.communityCount).toBeGreaterThan(0);
	} finally {
		await rm(packageDir, { recursive: true, force: true });
	}
});

const browserExamples = [
	{ slug: 'basic-usage', heading: /Browser Basic Usage/i },
	{ slug: 'attributes', heading: /Attribute Playground/i },
	{ slug: 'iteration', heading: /Iteration Demo/i },
	{ slug: 'modifying-graphs', heading: /Graph Mutations/i },
	{ slug: 'saving-loading', heading: /Saving & Loading/i },
];

for (const { slug, heading } of browserExamples) {
	test(`browser example \'${slug}\' renders output`, async ({ page }) => {
		await page.goto(`${BASE_URL}${EXAMPLE_BASE}/${slug}/index.html`);
		await expect(page.locator('h1')).toContainText(heading);
		await expect(page.locator('#output')).toContainText(/Network disposed/i);
	});
}

test('browser attribute API exposes names, info, and presence', async ({ page }) => {
	await page.goto(`${BASE_URL}${EXAMPLE_BASE}/attributes/index.html`);

	const result = await page.evaluate(async () => {
		const { loadHelios } = await import('/docs/examples/browser/utils/load-helios.js');
		const { default: HeliosNetwork, AttributeType } = await loadHelios();
		const net = await HeliosNetwork.create({ directed: true, initialNodes: 0, initialEdges: 0 });
		try {
			net.defineNodeAttribute('mass', AttributeType.Double, 2);
			net.defineEdgeAttribute('flag', AttributeType.Boolean, 1);
			net.defineNetworkAttribute('version', AttributeType.UnsignedInteger, 1);

			const nodeNames = net.getNodeAttributeNames();
			const edgeNames = net.getEdgeAttributeNames();
			const networkNames = net.getNetworkAttributeNames();

			const nodeInfo = net.getNodeAttributeInfo('mass');
			const edgeInfo = net.getEdgeAttributeInfo('flag');
			const networkInfo = net.getNetworkAttributeInfo('version');

			const selector = net.createNodeSelector();

			return {
				nodeNames,
				edgeNames,
				networkNames,
				nodeInfo,
				edgeInfo,
				networkInfo,
				selectorHasMass: selector.hasAttribute('mass'),
				netHasMissing: net.hasNodeAttribute('missing'),
			};
		} finally {
			net.dispose();
		}
	});

	expect(result.nodeNames).toEqual(expect.arrayContaining(['mass']));
	expect(result.edgeNames).toEqual(expect.arrayContaining(['flag']));
	expect(result.networkNames).toEqual(expect.arrayContaining(['version']));

	expect(result.nodeInfo).toEqual({ type: 5, dimension: 2, complex: false });
	expect(result.edgeInfo).toEqual({ type: 1, dimension: 1, complex: false });
	expect(result.networkInfo).toEqual({ type: 4, dimension: 1, complex: false });

	expect(result.selectorHasMass).toBe(true);
	expect(result.netHasMissing).toBe(false);
});

test('browser round-trips BXNet serialization', async ({ page }) => {
	await page.goto(`${BASE_URL}${EXAMPLE_BASE}/basic-usage/index.html`);

	const result = await page.evaluate(async () => {
		const { loadHelios } = await import('/docs/examples/browser/utils/load-helios.js');
		const { default: HeliosNetwork, AttributeType } = await loadHelios();
		const net = await HeliosNetwork.create({ directed: true, initialNodes: 0, initialEdges: 0 });
		try {
			const nodes = net.addNodes(2);
			const edges = net.addEdges([{ from: nodes[0], to: nodes[1] }]);
			net.defineNodeAttribute('mass', AttributeType.Float, 1);
			net.defineEdgeAttribute('capacity', AttributeType.Double, 1);
			net.defineNetworkAttribute('title', AttributeType.String, 1);

			net.withBufferAccess(() => {
				net.getNodeAttributeBuffer('mass').view[nodes[0]] = 3.25;
				net.getEdgeAttributeBuffer('capacity').view[edges[0]] = 7.5;
			});
			net.setNetworkStringAttribute('title', 'browser-bxnet');

			const payload = await net.saveBXNet();
			const restored = await HeliosNetwork.fromBXNet(payload);
			try {
				for (const [scope, name] of [['node', 'mass'], ['edge', 'capacity']]) {
					const meta = restored._ensureAttributeMetadata(scope, name);
					restored._attributePointers(scope, name, meta);
				}
				const snapshot = restored.withBufferAccess(() => ({
					directed: restored.directed,
					nodeCount: restored.nodeCount,
					edgeCount: restored.edgeCount,
					mass0: restored.getNodeAttributeBuffer('mass').view[0],
					capacity0: restored.getEdgeAttributeBuffer('capacity').view[0],
				}));
				return {
					...snapshot,
					title: restored.getNetworkStringAttribute('title'),
				};
			} finally {
				restored.dispose();
			}
		} finally {
			net.dispose();
		}
	});

	expect(result.directed).toBe(true);
	expect(result.nodeCount).toBe(2);
	expect(result.edgeCount).toBe(1);
	expect(result.mass0).toBeCloseTo(3.25);
	expect(result.capacity0).toBeCloseTo(7.5);
	expect(result.title).toBe('browser-bxnet');
});
