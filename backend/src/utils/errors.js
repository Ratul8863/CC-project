export class AppError extends Error {
  constructor(message, { status = 500, code = 'INTERNAL_ERROR', details = undefined } = {}) {
    super(message);
    this.name = 'AppError';
    this.status = status;
    this.code = code;
    this.details = details;
  }
}

// body-parser errors carry a `type` instead of an application code.
const BODY_PARSER_CODES = {
  'entity.too.large': 'PAYLOAD_TOO_LARGE',
  'entity.parse.failed': 'INVALID_JSON',
  'encoding.unsupported': 'UNSUPPORTED_ENCODING',
};

export function toErrorResponse(err) {
  const status = err.status || 500;
  const body = {
    ok: false,
    error: {
      code: err.code || BODY_PARSER_CODES[err.type] || 'INTERNAL_ERROR',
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
