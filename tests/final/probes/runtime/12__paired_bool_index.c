static int read_index(int input)
{
    int values[] = {11, 12, 13, 14, 15};
    int *middle = &values[2];
    _Bool index = (_Bool)input;

#ifdef EXPLICIT_PROMOTION
    return middle[(int)index];
#else
    return middle[index];
#endif
}

int main(void)
{
    return read_index(0) != 13 || read_index(1) != 14 ||
           read_index(3) != 14 || read_index(-1) != 14;
}
