// Üretici iş parçacığı: belirli aralıklarla tamsayı üretip tampona ekler.
#ifndef PRODUCER_H
#define PRODUCER_H

// pthread_create'e verdiğimiz fonksiyon. arg aslında bir ThreadContext işaretçisi;
// pthread_create yalnızca void * kabul ettiği için içeride dönüştürüyoruz.
void *producer_run(void *arg);

#endif
