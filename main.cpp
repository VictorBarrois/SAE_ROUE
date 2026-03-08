


//#include "EthernetInterface.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "mbed.h"
#include "rtos.h" // need for main thread sleep
#include "html.h" // need for html patch working with web server
#include "bloc_io.h"
#include <math.h>
#define RADIUS  0.2 // wheel size
#define NBPOLES 8 // magnetic pole number
#define DELTA_T 0.1 // speed measurement counting period
#define PI 3.141592

Bloc_IO MyPLD(p25,p26,p5,p6,p7,p8,p9,p10,p23,p24);// instantiate object needed to communicate with PLD
    // analog input connected to mbed 
    // valid pmw mbed pin
Serial pc(USBTX, USBRX); // tx, rx
    // Top_Hall Pin
    
Ticker tic; 
Ticker tik;
InterruptIn valid_hall(p22);
void Top_hall();
void init();
void vitesse(void);
void p_gaz(void);
void min_max(void);
AnalogIn Vgaz (p17);

/************ persistent file parameters section *****************/
LocalFileSystem local("local");               // Create the local filesystem under the name "local"
 

int cpt_hall, cpt_partiel=0;
float v;
float min, max;
char minmax=0;
int consigne_pwm, hall, dir, flta, brake, over_current;
float vgaz, vgazmin, vgazmax;
float pente, b;
int pwm;
float bride, v_bride;
int mode = 0, cpt_t = 0, cpt_p = 0;
float trip=0;
    
    
FILE *fichier;

/********************* web server section **********************************/

var_field_t tab_balise[10];  //une balise est présente dans le squelette
int giCounter=0;// acces counting


/*********************** can bus section  ************/
         // determine message ID used to send Gaz ref over can bus
#define _CAN_DEBUG // used to debug can bus activity
//#define USE_CAN_REF // uncomment to receive gaz ref over can_bus
CAN can_port (p30, p29); // initialisation du Bus CAN sur les broches 30 (rd) et 29(td) for lpc1768 + mbed shield
bool bCan_Active=false;



DigitalOut led1(LED1); //initialisation des Leds présentes sur le micro-controleur Mbed*/
DigitalOut led2(LED2);
DigitalOut led3(LED3); // blink when can message is sent
DigitalOut led4(LED4); // blink when can message is received 


 
//************ local function prototypes *******************


 
/**************** Read persistent data from text file located on local file system ****************/



/**************** write persitant  data to text file located on local file system ****************/




//************** calibation gaz function needed to record min_gaz and max_gaz value to persistent text file  ******************


// ************top hall counting interrupt needed for speed measurement


//********************** timer interrupt for speed measurement each 100ms  *************************

    



//********************* Timer Interrupt for gaz ref management each 10ms   ********************



/********* main cgi function used to patch data to the web server thread **********************************/
void CGI_Function(void) // cgi function that patch web data to empty web page
{  char ma_chaine4[128]={};// needed to form html response  

 sprintf (ma_chaine4,"{\"vitesse\":%.2lf,\"gaz\":%d,\"mode\":%d,\"brake\":%d,\"bride\":%.2lf, \"trip\":%.2lf}", v, consigne_pwm*100/255, mode, brake, bride, trip);// convert speed as ascii string
 Send_Json (ma_chaine4);// patch first label with dyn.string
if(giCounter==32){
    giCounter = 0;
}
else{
    giCounter=giCounter+1; 
}

}
    
    
  /*********************** CAN BUS SECTION  **********************/
    

/*void CAN_REC_THREAD(void const *args)
{ int iCount,iError;

 while (bCan_Active)
 {Thread::wait(10);// wait 100ms  
    // code todo
      
    }
    
}*/


void init() { // fonction d'initialisation
    MyPLD.write(0);
}    

void min_max(void) {
    FILE *fichier = fopen("/local/GRALT.txt", "r"); // lis les valeurs de min et de max
    if (fichier!= NULL){
        fscanf(fichier,"min=%f max=%f bride=%f", &min, &max, &v_bride); // min max  bride
        fclose(fichier);
    }
    else {
        printf("erreur lors de la lecture du fichier \n\r"); // force les valeurs de min et de max si erreur de lecture du fichier
        min = 0.16;
        max = 0.36;
    }
}

void Top_hall(void) {
    cpt_hall = cpt_hall + 1;
    cpt_partiel = cpt_partiel + 1;
}


void vitesse(void) {
    v = ((cpt_hall * 2 * PI * RADIUS) / (6 * NBPOLES * DELTA_T)) * 3.6;
    cpt_hall = 0;
    trip += v / 3.6 / 10;
  }

void p_gaz(void) { // fonction ticker tous les 0.08 sec  
    brake = MyPLD.read() & 0x20;
    if (brake == 0) {
        consigne_pwm = 0;
    }
    else {
        if (mode == 0){ //mode = 0 --> auto
            vgaz = Vgaz.read();
            if (vgaz <= min || v > bride) {
                consigne_pwm = 0;
            }
            else if (vgaz >= max) {
                consigne_pwm = 255;
            }
                else {
                    pente = (255 / (max - min));
                    consigne_pwm = pente * (vgaz - min);
                }
        }
        else { //mode = 1 --> manu
            consigne_pwm = pwm;
        }
    }
    MyPLD.write(consigne_pwm);
}


//*************************** main function *****************************************
int main() {
char cChoix=0;
init();
min_max();
mode = 0;

valid_hall.mode(PullUp);
valid_hall.rise(&Top_hall); 

tic.attach(&vitesse,0.1);
tik.attach(&p_gaz, 0.08);

pc.printf("min = %.2f   max = %.2f   bride = %.2f \r\n\r\n",min ,max, v_bride);
 

//***************************************** web section ********************************************/
// Init_Web_Server(&CGI_Function); // create and initialize tcp server socket and pass function pointer to local CGI function
// Thread WebThread(Web_Server_Thread);// create and launch web server thread
/********* main cgi function used to patch data to the web server thread **********************************/

Init_Web_Server(&CGI_Function); // create and initialize tcp server socket and pass function pointer to local CGI function
Thread WebThread(Web_Server_Thread);// create and launch web server thread
//Gen_HtmlCode_From_File("/local/pagecgi2.htm",tab_balise,2);// read and localise ^VARDEF[X] tag in empty html file 




//******************************************* end web section  ************************************* / 

wait(0.5);

pc.printf("\n\r\n\r programme scooter mbed \n\r\n\r");


//********************* can bus section initialisation *******************************************
//bCan_Active=true;// needed to lauchn CAN thread
//Thread CanThread(CAN_REC_THREAD);// create and launch can receiver  thread
//********************* end can bus section *****************************************************

while(cChoix!='q' and cChoix!='Q')
{pc.printf("\n\r\n\r veuillez saisir un choix parmi la liste proposee: \r\n\r\n");
pc.printf(" m: manu \n\r");
pc.printf(" a: auto \n\r");
pc.printf(" c: calibration poignee \n\r");
pc.printf(" r: afficheur registre \r\n");
pc.printf(" b: bridage \n\r");
pc.printf(" q: quitter \n\r\n\r\r\n");

 
 
 /************* multithreading : main thread need to sleep in order to allow web response */
 while (pc.readable()==0) // determine if char availabler
 {Thread::wait(10);} // wait 10 until char available on serial input
 /************* end of main thread sleep  ****************/ 
 
/*DATA_IN0	--	HALLA
DATA_IN1	--	HALLB
DATA_IN2	--	HALLC
DATA_IN3	--	DIRECTION (1=AV 0=AR)
DATA_IN4	--	FLTA (actif=1) 
DATA_IN5	--	BRAKE* (actif =0)
DATA_IN6	--	OVER_CURRENT* (actif=0)*/
pc.scanf(" %c",&cChoix);
switch (cChoix) {
    case 'b':           pc.printf("vitesse de bride : ");
                        pc.scanf("%f", &bride); 
                        fichier = fopen("/local/GRALT.txt", "w"); // "w" pour écriture
                            if(fichier!=NULL){
                                fprintf(fichier, "min=%f max=%f bride=%f",min, max, bride);
                                fclose(fichier);
                            }
                            else{
                                pc.printf("erreur d'ecriture");
                            } 
                        break;
                        
    case 'c':               tik.detach();
                            pc.printf("mettre la poignee au minimum et appuyer sur i \n\r");
                            pc.scanf(" %c",&minmax);
                            if (minmax == 'i') {
                                min = Vgaz.read();
                                printf("Vgaz_min = %.2f \n\r\n\r", min);
                            }
                            pc.printf("mettre la poignee au maximum et appuyer sur x \n\r");
                            pc.scanf(" %c",&minmax);
                            if (minmax == 'x') {
                                max = Vgaz.read();
                                printf("Vgaz_max = %.2f \n\r\n\r", max);
                            }
                            fichier = fopen("/local/GRALT.txt", "w"); // "w" pour écriture
                            if(fichier!=NULL){
                                fprintf(fichier, "min=%f max=%f bride=%f",min, max, bride);
                                fclose(fichier);
                            }
                            else{
                                pc.printf("erreur d'ecriture");
                            } 
                            tik.attach(&p_gaz, 0.08); break;

    case 'm':   mode = 1; 
                pc.printf(" saisir rapport cyclique (entre 0 et 255) : \r\n");
                pc.scanf("%d",&pwm); 
                break;
    
    case 'a': pc.printf("Mode automatique active");
             mode = 0; break;

    case 'r': pc.printf("Hall : ");
              hall = MyPLD.read() & 0x07;
              pc.printf("%d \n\r", hall);
              pc.printf("trip %lg\r\n", trip);
              pc.printf("Direction : "); 
              dir = MyPLD.read() & 0x08;
              if(dir == 8) {
                    pc.printf("marche avant \n\r");
                 }
                 else {
                       pc.printf("marche arriere \n\r");
                    }  
                    pc.printf("vitesse : ");
                    pc.printf("%.2lf km/h \n\r",v);
                    pc.printf("Defaillance : "); 
                    flta = MyPLD.read() & 0x10;
                    if(flta == 0) {
                        pc.printf("actif \n\r");
                    }
                        else {
                            pc.printf("inactif \n\r");
                            }
                            pc.printf("Brake : "); 
                            brake = MyPLD.read() & 0x20;
                            if(brake == 0) {
                                pc.printf("actif \n\r");
                            }
                                else {
                                    pc.printf("inactif \n\r");
                                }  
                                pc.printf("over_current : "); 
                                over_current = MyPLD.read() & 0x30;
                                if(over_current == 0) {
                                    pc.printf("sur intensite de courant \n\r");
                                }
                                    else {
                                        pc.printf("inactif \n\r");
                                    }break;
    case 'q': 
    tik.detach();
    init(); 
    break;
}
} // end while
 
  //************** thread deinit *********************
     //DeInit_Web_Server();




     //bCan_Active=false;
     //CanThread=false;// close can received thread
    pc.printf("\n\r\n\r fin programme scooter mbed \n\r\n\r");
} // end main
