int missing(void);
#define INVOKE missing
int helper(void)
{
    return INVOKE();
}
