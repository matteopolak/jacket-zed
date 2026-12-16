// A comment.
// <- comment

limit :: 10;
// <- constant
//       ^ number

add :: (a: int, b: int) -> int {
// <- function
//      ^ variable.parameter
//         ^ type.builtin
    return a + b;
//  ^ keyword
//           ^ operator
}

Point :: struct {
// <- type
//        ^ keyword
    x: float;
//     ^ type.builtin
}

main :: () {
    name := "text\n";
//          ^ string
//               ^ string.escape
    total := add(1, 2);
//           ^ function
    #run print("done");
//  ^ keyword.directive
}
