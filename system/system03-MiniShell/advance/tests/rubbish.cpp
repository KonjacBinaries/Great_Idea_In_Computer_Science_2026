#include <bits/stdc++.h>
using namespace std;
struct ququ {
    int fuck;
    ququ &operator=(const ququ &) = delete;
    ququ &operator=(ququ &&) = delete;
};
ququ func() {
    return ququ{2};
}
int main() {
    func();
    return 0;
}