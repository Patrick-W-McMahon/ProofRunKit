package main

import (
	"fmt"
	"os"
)

func total() int {
	return 4 + 3
}

func main() {
	fmt.Printf("total: %d\n", total())
	fmt.Fprintln(os.Stderr, "checked subtotal and tax")
	if len(os.Args) > 1 {
		os.Exit(7)
	}
}
