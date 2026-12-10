import { Router } from 'express';
import * as ctrl from '../controllers/compilerController.js';
import { asyncHandler } from '../middleware/asyncHandler.js';

const router = Router();

router.get('/health', asyncHandler(ctrl.health));
router.get('/compiler/capabilities', asyncHandler(ctrl.capabilities));
router.get('/compiler/examples', asyncHandler(ctrl.examples));
router.get('/compiler/examples/:id', asyncHandler(ctrl.exampleById));
router.post('/compiler/check', asyncHandler(ctrl.check));
router.post('/compiler/analyze', asyncHandler(ctrl.analyze));
router.post('/compiler/compile', asyncHandler(ctrl.compile));
router.post('/compiler/run', asyncHandler(ctrl.run));
router.get('/compiler/artifacts/:jobId/:type', asyncHandler(ctrl.artifact));
router.get('/compiler/tests/summary', asyncHandler(ctrl.testsSummary));

export default router;
