#include "../source/car.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    CarSupply s = {0};
    uint64_t t = UINT32_MAX - 100;
    assert(car_update(&s, t, 1000, false, false, false, true) == CAR_RUN);
    assert(car_update(&s, t, 1000, true, false, false, true) == CAR_RUN);
    assert(car_update(&s, t, 1000, false, false, false, true) == CAR_PAUSE && s.resume);
    assert(car_update(&s, t + 599999, 1000, false, false, false, false) == CAR_WAIT);
    assert(car_update(&s, t + 600000, 1000, false, false, false, false) == CAR_OFF);
    assert(car_update(&s, t + 600001, 1000, true, true, false, false) == CAR_OFF);
    assert(car_update(&s, t + 600002, 1000, true, false, false, false) == CAR_RESTORE && s.resume);
    assert(car_update(&s, t, 1000, true, true, false, false) == CAR_PAUSE && !s.resume);
    assert(car_update(&s, t, 1000, true, true, true, false) == CAR_WAIT);
    assert(car_update(&s, t, 1000, true, false, false, false) == CAR_RESTORE && !s.resume);
    assert(car_update(&s, t, 1000, false, false, false, true) == CAR_PAUSE);
    assert(car_update(&s, t, 1000, false, false, true, false) == CAR_RESTORE);
    int16_t data[] = {1, -2, 3, -4, 5, -6};
    car_channels(data, 3, 0);
    car_channels(data, 1, 1);
    car_channels(data + 2, 1, 2);
    assert(data[0] == 1 && !data[1] && !data[2] && data[3] == -4 && data[4] == 5 && data[5] == -6);
    puts("PASS car supply edges, paused state, lid, timeout, cancel and channel isolation");
}
