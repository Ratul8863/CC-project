import { toErrorResponse } from '../utils/errors.js';

export function errorHandler(err, _req, res, _next) {
  const { status, body } = toErrorResponse(err);
  res.status(status).json(body);
}

export function notFound(_req, res) {
  res.status(404).json({
    ok: false,
    error: { code: 'NOT_FOUND', message: 'Endpoint not found' },
  });
}
