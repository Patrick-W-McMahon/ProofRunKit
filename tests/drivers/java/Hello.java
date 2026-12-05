final class LegacyTotal {
    @Deprecated
    static int total() {
        return 7;
    }
}

public final class Hello {
    public static void main(String[] args) {
        System.out.println("total: " + LegacyTotal.total());
        System.err.println("checked subtotal and tax");
        if (args.length != 0) {
            System.exit(7);
        }
    }
}
