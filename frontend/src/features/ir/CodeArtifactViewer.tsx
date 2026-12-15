import type { ReactNode } from 'react';
import { CopyButton, DownloadButton, StageEmpty, StagePanel } from '../../components/StagePanel';

export function CodeArtifactViewer({
  title,
  description,
  details,
  code,
  filename,
  emptyHint,
}: {
  title: string;
  description: string;
  details?: ReactNode;
  code: string | null | undefined;
  filename: string;
  emptyHint: string;
}) {
  return (
    <StagePanel
      title={title}
      description={description}
      actions={
        code ? (
          <>
            <CopyButton text={code} />
            <DownloadButton text={code} filename={filename} />
          </>
        ) : null
      }
      details={details}
    >
      {!code ? (
        <StageEmpty title={`No ${title} yet`}>{emptyHint}</StageEmpty>
      ) : (
        <pre className="code-scroll">{code}</pre>
      )}
    </StagePanel>
  );
}
