import express from 'express';
import cors from 'cors';
import helmet from 'helmet';
import morgan from 'morgan';
import rateLimit from 'express-rate-limit';
import { config } from './config/index.js';
import compilerRoutes from './routes/compiler.js';
import { errorHandler, notFound } from './middleware/errorHandler.js';

export function createApp() {
  const app = express();

  app.disable('x-powered-by');
  app.use(helmet({ contentSecurityPolicy: false }));
  app.use(
    cors({
      origin(origin, cb) {
        if (!origin) return cb(null, true); // curl / same-origin
        if (config.corsOrigin.includes(origin)) return cb(null, true);
        return cb(null, false);
      },
      credentials: false,
    }),
  );
  app.use(morgan(config.nodeEnv === 'production' ? 'combined' : 'dev'));
  app.use(
    express.json({
      // room for source + stdin (JSON escaping can double them); field limits are checked per request
      limit: Math.max(Math.max(config.maxSourceBytes, config.maxC17SourceBytes) * 2 + config.maxStdinBytes * 2 + 4096, 64 * 1024),
    }),
  );

  app.use(
    rateLimit({
      windowMs: config.rateLimitWindowMs,
      max: config.rateLimitMax,
      standardHeaders: true,
      legacyHeaders: false,
      message: {
        ok: false,
        error: { code: 'RATE_LIMITED', message: 'Too many requests' },
      },
    }),
  );

  app.get('/', (_req, res) => {
    res.json({
      name: 'C Minor Compiler Studio API',
      version: '1.0.0',
      trustedLocalOnly: config.trustedLocalOnly,
      docs: '/api/health',
    });
  });

  app.use('/api', compilerRoutes);
  app.use(notFound);
  app.use(errorHandler);
  return app;
}

export default createApp;
