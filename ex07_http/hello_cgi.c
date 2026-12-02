#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    const char *method = getenv("REQUEST_METHOD");

    printf("Content-Type: text/plain; charset=utf-8\r\n\r\n");
    printf("CGI program executed: REQUEST_METHOD=%s\n",
           method ? method : "unknown");
    return 0;
}
