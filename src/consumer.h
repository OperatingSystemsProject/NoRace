// Tüketici iş parçacığı: tampondan öğe alıp işler.
// Çıkış tamponu tanımlıysa (B>C3>A) işlediği öğeyi oraya ekler.
#ifndef CONSUMER_H
#define CONSUMER_H

// pthread_create'e verdiğimiz fonksiyon. arg aslında bir ThreadContext işaretçisi.
void *consumer_run(void *arg);

#endif
