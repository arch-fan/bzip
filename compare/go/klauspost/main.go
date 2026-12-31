// The gzip of github.com/klauspost/compress.
package main

import (
	"compare/run"

	"github.com/klauspost/compress/gzip"
)

func main() {
	run.Main(func(level int) (run.Writer, error) { return gzip.NewWriterLevel(nil, level) }, new(gzip.Reader))
}
