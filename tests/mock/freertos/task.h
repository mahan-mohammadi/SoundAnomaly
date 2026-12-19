#pragma once
inline void vTaskDelay(int){} template<class... A> int xTaskCreatePinnedToCore(A...){return 1;}
inline unsigned uxTaskGetStackHighWaterMark(void*){return 4096;}
