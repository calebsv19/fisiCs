int escape(int stop) {
    for (int i = 0; ; ++i) {
        if (i == stop) goto done;
    }
done: ;
}
