import { installHeliosSessionWorker } from './HeliosSessionWorkerCore.js';
import createHeliosModule from '../../moduleFactory.js';

installHeliosSessionWorker({
	createModule: createHeliosModule,
	post: (message, transfer) => globalThis.postMessage(message, transfer),
	onMessage: (handler) => {
		globalThis.onmessage = (event) => handler(event.data);
	},
});

