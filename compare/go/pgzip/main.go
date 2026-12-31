// github.com/klauspost/pgzip as a program: LEVEL|-d FILE, to the standard output.
package main

import (
	"bufio"
	"io"
	"os"
	"strconv"

	"github.com/klauspost/pgzip"
)

func main() {
	if err := run(os.Args[1], os.Args[2]); err != nil {
		os.Stderr.WriteString("pgzip: " + err.Error() + "\n")
		os.Exit(1)
	}
}

func run(level, path string) error {
	in, err := os.Open(path)
	if err != nil {
		return err
	}
	if level == "-d" {
		r, err := pgzip.NewReader(bufio.NewReaderSize(in, 1<<20))
		if err != nil {
			return err
		}
		_, err = io.Copy(os.Stdout, r)
		return err
	}
	n, err := strconv.Atoi(level)
	if err != nil {
		return err
	}
	w, err := pgzip.NewWriterLevel(os.Stdout, n)
	if err != nil {
		return err
	}
	if _, err := io.Copy(w, in); err != nil {
		return err
	}
	return w.Close()
}
