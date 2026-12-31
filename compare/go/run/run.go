// Package run is ../../c/runner.c in Go.
package run

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"io"
	"os"
	"strconv"
	"strings"
	"time"
)

// This level is to decompress. Those of these packages that are less have other meanings.
const open = -1

// Writer is what the packages have to compress with.
type Writer interface {
	io.WriteCloser
	Reset(io.Writer)
}

// Reader is what the packages have to decompress with.
type Reader interface {
	io.Reader
	Reset(io.Reader) error
}

type sink struct {
	out  []byte
	size int
}

func (s *sink) Write(p []byte) (int, error) {
	if copy(s.out[s.size:], p) != len(p) {
		return 0, io.ErrShortBuffer
	}
	s.size += len(p)
	return len(p), nil
}

func check(err error) {
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}

// Main is the whole program, with the package that it is given.
func Main(writer func(level int) (Writer, error), reader Reader) {
	level, err := strconv.Atoi(os.Args[1])
	check(err)
	rounds, err := strconv.Atoi(os.Args[2])
	check(err)
	ms, err := strconv.Atoi(os.Args[3])
	check(err)
	var files [][]byte
	room := 0
	for _, path := range os.Args[4:] {
		file, err := os.ReadFile(path)
		check(err)
		files = append(files, file)
		n := len(file) + len(file)/8 + 1024
		if level == open {
			n = int(binary.LittleEndian.Uint32(file[len(file)-4:]))
		}
		room = max(room, n)
	}
	s := sink{out: bytes.Repeat([]byte{1}, room+1)}
	var in bytes.Reader
	before := memory("VmRSS:")
	var w Writer
	if level != open {
		w, err = writer(level)
		check(err)
	}
	best, spent, size := time.Duration(1<<62), time.Duration(0), 0
	for r := 0; r < rounds || spent < time.Duration(ms)*time.Millisecond; r++ {
		size = 0
		start := time.Now()
		for _, file := range files {
			if level != open {
				s.size = 0
				w.Reset(&s)
				_, err = w.Write(file)
				check(err)
				check(w.Close())
				size += s.size
				continue
			}
			in.Reset(file)
			check(reader.Reset(&in))
			// There is room for one byte more, so it stops at the end of the file, with its checksum.
			n, err := io.ReadFull(reader, s.out)
			if err != io.ErrUnexpectedEOF {
				check(err)
			}
			size += n
		}
		took := time.Since(start)
		spent += took
		best = min(best, took)
	}
	fmt.Println(size, best.Nanoseconds(), memory("VmHWM:")-before)
}

// A line of /proc/self/status, in KiB.
func memory(name string) int {
	status, err := os.ReadFile("/proc/self/status")
	check(err)
	for line := range strings.Lines(string(status)) {
		if fields := strings.Fields(line); fields[0] == name {
			size, err := strconv.Atoi(fields[1])
			check(err)
			return size
		}
	}
	return 0
}
