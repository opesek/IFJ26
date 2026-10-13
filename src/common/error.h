/**
 * 
 * File: error.h
 * Author: Matyáš Vrňák, Adam Frýdek, Odřej Pešek, Július Kundrát
 * Reviewer: Matyáš Vrňák, Adam Frýdek, Odřej Pešek, Július Kundrát
 * Date: 10.10.26
 * 
 * Description: 
 * 
 */


 /*
 
    Zdde budou errory a verejna funkce na volani

 */

 typedef enum{
   OK = 0,
   INTER_ERROR = 99
 } error_t;


void error_exit(int line, int col, char* msg, error_t err); // later change char* to dynstring
