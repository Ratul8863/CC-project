#include <stdio.h>
#include <string.h>
struct Node  {  int v ;  struct Node *next ;   }  ; 
int sum ( const int *a, int n )   {  int s = 0 ;  for  ( int i = 0 ;  i < n ;  i++ )  s += a[i] ;  return s ;  ... } 
int main ( void )   { 
    int a[5] =  { 1, 2, 3, 4, 5 }  ; 
    char buf[16] ; ]    strcpy ( buf, "hi" )  ; 
    struct Node n =  { 1, NULL }  ; 
    if  ( sum ( a, 5 )  > 10 )   {  printf ( ... %d\n", buf, n.v )  ;   } 
    while  ( n.v < 3 )  n.v++ ; 
    switch  ( n.v )   {  case 3: puts ( "three" )  ;  break ;  default: break ;   } 
    return 0 ; 
 } 
