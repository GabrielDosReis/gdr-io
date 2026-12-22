// Copyright (C) 2026, Gabriel Dos Reis.
//
// GDR.IO.File -- file I/O facilities.
//
// Primary module interface. It re-exports the component partitions; consumers
// write `import GDR.IO.File;` and gain every facility regardless of how the
// implementation is partitioned internally.
export module GDR.IO.File;

export import :Contents;
