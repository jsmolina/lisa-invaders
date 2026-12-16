#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
static unsigned count_shots(void){unsigned i,n=0;for(i=0;i<3;i++)n+=player_bullets[i].live;return n;}
int main(void){unsigned i;int before;control_mode=MOUSE_MODE;game_init();assert(state==TITLE&&alien_count==55);game_update(0,16,0);assert(state==PLAY&&lives==3&&wave==1);
 for(i=0;i<100;i++)game_update(0,0,320);assert(count_shots()==0);
 game_update(16,16,320);assert(count_shots()==0);game_update(0,256,320);assert(count_shots()==1);
 game_update(0,128,320);assert(control_mode==KEYBOARD_MODE);before=ship_x;game_update(4|32,0,320);assert(ship_x==before-1);game_update(0,0,0);assert(ship_x==before-1);game_update(4,0,320);assert(ship_x==before-5);game_update(8|32,0,320);assert(ship_x==before-4);game_update(8,0,320);assert(ship_x==before);
 memset(player_bullets,0,sizeof player_bullets);for(i=0;i<14;i++)game_update(0,0,0);game_update(0,256,0);assert(!count_shots());game_update(16,16,0);assert(count_shots()==1);
 paused=1;before=ticks;for(i=0;i<100;i++)game_update(8,16,0);assert(ticks==before);paused=0;
 game_init();control_mode=KEYBOARD_MODE;game_update(0,16,0);
 /* Tier score, shield erosion, ship death, high-score and wave fixtures. */
 player_bullets[0]=(Bullet){112*256,57*256,0,0,1};game_update(0,0,0);assert(score==30&&alien_count==54&&!aliens[0]);
 player_bullets[0]=(Bullet){100*256,243*256,0,0,1};assert(bunkers[0][0][1]&&bunkers[0][0][2]);game_update(0,0,0);assert(!bunkers[0][0][1]);
 player_bullets[0]=(Bullet){106*256,243*256,0,0,1};game_update(0,0,0);assert(!bunkers[0][0][2]&&!player_bullets[0].live);
 for(i=0;i<3;i++){enemy_bullets[0]=(Bullet){320*256,286*256,0,0,1};game_update(0,0,0);assert(lives==2-i&&respawn_timer==45);while(respawn_timer)game_update(0,0,0);}
 assert(state==END&&high_score==30);game_update(0,16,0);assert(state==TITLE);game_update(0,16,0);assert(state==PLAY&&lives==3&&score==0&&alien_count==55&&control_mode==KEYBOARD_MODE);
 memset(aliens,0,sizeof aliens);alien_count=0;game_update(0,0,0);assert(state==WAVE_CLEAR&&wave==2);for(i=0;i<75;i++)game_update(0,0,0);assert(state==PLAY&&alien_count==55);
 /* One simulated second is 50 ticks. Native speed preserves the former
    on-screen rate; the first march is 560 ms and later marches are 720 ms. */
 game_init();control_mode=KEYBOARD_MODE;game_update(0,16,0);ship_x=22;
 for(i=0;i<50;i++)game_update(8,0,0);assert(ship_x==270&&ticks==50);
 game_init();control_mode=KEYBOARD_MODE;game_update(0,16,0);ship_x=100;
 for(i=0;i<25;i++)game_update(8,0,0);assert(ship_x==224);
 game_init();game_update(0,16,0);for(i=0;i<27;i++)game_update(0,0,0);assert(fleet_x==112);
 game_update(0,0,0);assert(fleet_x==121);for(i=0;i<35;i++)game_update(0,0,0);assert(fleet_x==121);
 game_update(0,0,0);assert(fleet_x==130);
 puts("PASS 55-alien fleet, controls, no autofire, manual shots, release, pause, shields, tier score, lives, replay, waves and reference movement rates");}
