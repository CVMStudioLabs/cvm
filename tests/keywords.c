typedef unsigned long Word;
enum state { idle, active = 3 };
struct config { const char *name; float gain; double scale; };
union bits { signed short s; unsigned int u; };
extern volatile Word ticks;

static int check(register int n) {
    auto int i = 0;
    do {
        if (n < 0) goto out;
        else ++i;
    } while (i < n);
    for (; i > 0; --i) {
        switch (i) {
        case 2: continue;
        default: break;
        }
    }
out:
    return sizeof(union bits);
}

int main(void) { return check(3); }
