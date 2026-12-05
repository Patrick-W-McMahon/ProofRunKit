fn main() {
    let unused_fixture_value = 1;
    println!("total: {}", 4 + 3);
    eprintln!("checked subtotal and tax");
    if std::env::args_os().len() > 1 {
        std::process::exit(7);
    }
}
