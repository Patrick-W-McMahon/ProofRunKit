package main

import "testing"

func TestTotal(t *testing.T) {
	if got := total(); got != 7 {
		t.Fatalf("total() = %d, want 7", got)
	}
}
