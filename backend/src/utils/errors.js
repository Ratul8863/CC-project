export class AppError extends Error {
  constructor(message, { status = 500, code = 'INTERNAL_ERROR', details = undefined } = {}) {
    super(message);
    this.name = 'AppError';
    this.status = status;
    this.code = code;
    this.details = details;
  }
}

export function toErrorResponse(err) {
  const status = err.status || 500;
  const body = {
    ok: false,
    error: {
      code: err.code || 'INTERNAL_ERROR',
      message: status >= 500 ? 'Internal server error' : err.message,
    },
  };
  if (err.details && status < 500) {
    body.error.details = err.details;
  }
  if (process.env.NODE_ENV !== 'production' && status >= 500 && err.message) {
    body.error.debug = err.message;
  }
  return { status, body };
}
