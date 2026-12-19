int missing(int value);

/* missing(42) is not a call here. */
int main(void)
{
    return 3 +
        missing(4);
}
