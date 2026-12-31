// The compress/gzip of Go.
package main

import (
	"compress/gzip"

	"compare/run"
)

func main() {
	run.Main(func(level int) (run.Writer, error) { return gzip.NewWriterLevel(nil, level) }, new(gzip.Reader))
}
