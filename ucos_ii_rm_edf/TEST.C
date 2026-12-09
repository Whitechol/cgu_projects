#include <stdio.h>
#include "includes.h"

#define          TASK_STK_SIZE     512       
#define          TASK_START_ID       0       
#define          TASK_CLK_ID         1
#define          TASK_START_PRIO    10       
#define          TASK_CLK_PRIO      11

#define          PERIODIC_TASK_START_ID      20   
#define          PERIODIC_TASK_START_PRIO    20                                 

typedef struct {
    INT32U  RemainTime;
    INT32U  ExecutionTime;
    INT32U  Period;
    INT32U  Deadline;
    INT32U  EndTime;
} TASK_EXTRA_DATA;

OS_STK        TaskStartStk[TASK_STK_SIZE];            
OS_STK        TaskClkStk[TASK_STK_SIZE];              

OS_STK TaskStk[8][TASK_STK_SIZE];
TASK_EXTRA_DATA  TaskExtraData[8]; 
INT8U NumberOfTasks; 
INT8U PrioTbl[8];
INT8U ExecutionTime[8]; 
INT8U PeriodTime[8]; 
INT32U  MyStartTime;
static int timeline_x = 0;
static int timeline_y = 0;
// 用來記錄現在是哪個週期任務在跑 (初始化為 255 代表沒人)
INT8U CurrentRunningPeriodicTask = 255;

void  TaskStart(void *data);                  
static  void  TaskStartCreateTasks(void);
static  void  TaskStartDispInit(void);
static  void  TaskStartDisp(void);
void  TaskClk(void *data);
void  PeriodicTask(void *data); 

void main (void)
{
    FILE *InputFile; 
    INT8U i;
    INT8U j;
    INT8U rank;
    float total_utilization = 0.0;

    InputFile = fopen("Input.txt","r");
    if (InputFile == NULL) {
        PC_DispStr(0, 0, "Error: Cannot open Input.txt!", DISP_FGND_WHITE + DISP_BGND_RED);
        exit(1);
    }
    fscanf(InputFile, "%d", &NumberOfTasks);

    if (NumberOfTasks > 7) {
        printf("Error: Tasks > 7!\n");
        fclose(InputFile);
        exit(1);
    }

    for(i=0; i< NumberOfTasks; i++)
    {
        fscanf(InputFile,"%d %d", &ExecutionTime[i], &PeriodTime[i]); 
        total_utilization += (float)ExecutionTime[i] / (float)PeriodTime[i];

        TaskExtraData[i].ExecutionTime = ExecutionTime[i] * OS_TICKS_PER_SEC;
        TaskExtraData[i].Period = PeriodTime[i] * OS_TICKS_PER_SEC; 
        TaskExtraData[i].Deadline = PeriodTime[i] * OS_TICKS_PER_SEC; 
        TaskExtraData[i].RemainTime = ExecutionTime[i] * OS_TICKS_PER_SEC; 
        PrioTbl[i] = i;
    }
    fclose(InputFile);

    if (total_utilization > 0.65) {
        printf("Error: Utilization (%.2f%%) > 65%% in RM schedule!\n", total_utilization * 100);
        exit(1);
    }

    /* RM */
    for(i=0; i < NumberOfTasks; i++) {
        rank = 0;
        for(j=0; j < NumberOfTasks; j++) {
            if (i != j) {
                if (TaskExtraData[j].Period < TaskExtraData[i].Period) {
                    rank++;
                }
                else if ((TaskExtraData[j].Period == TaskExtraData[i].Period) && (j < i)) {
                    rank++;
                }
            }
        }
        PrioTbl[i] = rank;
    }

    PC_DispClrScr(DISP_FGND_WHITE);                        
    OSInit();                                              
    PC_DOSSaveReturn();                                    
    PC_VectSet(uCOS, OSCtxSw);                             
    PC_ElapsedInit();                                      

    /* ?? 修正 1：非週期任務，最後補上兩個 0 */
    OSTaskCreateExt(TaskStart, (void *)0, &TaskStartStk[TASK_STK_SIZE - 1], TASK_START_PRIO, TASK_START_ID, &TaskStartStk[0], TASK_STK_SIZE, (void *)0, OS_TASK_OPT_STK_CHK | OS_TASK_OPT_STK_CLR);
    OSStart();                                             
}

void  TaskStart (void *pdata)
{
#if OS_CRITICAL_METHOD == 3                                
    OS_CPU_SR  cpu_sr;
#endif
    INT16S     key;

    pdata = pdata;                                         
    TaskStartDispInit();                                   

    OS_ENTER_CRITICAL();                                   
    PC_VectSet(0x08, OSTickISR);
    PC_SetTickRate(OS_TICKS_PER_SEC);                      
    OS_EXIT_CRITICAL();

    OSStatInit();                                          
    TaskStartCreateTasks();                                

    for (;;) {
        TaskStartDisp();                                   
        if (PC_GetKey(&key)) {                             
            if (key == 0x1B) {                             
                PC_DOSReturn();                            
            }
        }
        OSTimeDly(OS_TICKS_PER_SEC);                       
    }
}

static  void  TaskStartDispInit (void)
{
    char s[85]; 
    INT8U i, j;
    if (SCHED_MODE == 0)
        PC_DispStr( 0,  0, "                      RM Scheduler Simulation Platform                          ", DISP_FGND_WHITE + DISP_BGND_RED + DISP_BLINK);
    else if (SCHED_MODE == 1)
        PC_DispStr( 0,  0, "                     EDF Scheduler Simulation Platform                          ", DISP_FGND_WHITE + DISP_BGND_RED + DISP_BLINK);
    PC_DispStr( 0,  1, "                               Final Project                                    ", DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);
    PC_DispStr( 0,  2, "                                                                                ", DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);
    PC_DispStr( 0,  3, "Task           Start Time  End Time    Deadline    Period      Execution   Run  ", DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);
    PC_DispStr( 0,  4, "-------------  ----------  ----------  ----------  ----------  ----------  ---- ", DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);
    PC_DispStr( 0, 13, "Running Sequence Timeline:                                                      ", DISP_FGND_WHITE + DISP_BGND_BLACK);
    
    for(i=0; i< NumberOfTasks; i++)
    {
        sprintf(s,"Task%1d()    :                                       %2d           %2d              ", i+1, PeriodTime[i], ExecutionTime[i]);
        PC_DispStr(0, 5+i, s, DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);
    }
    PC_DispStr( 0, 22, "#Tasks          :        CPU Usage:     %%                                       ", DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);
    PC_DispStr( 0, 23, "#Task switch/sec:                                                               ", DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);
    PC_DispStr( 0, 24, "                            <-PRESS 'ESC' TO QUIT->                             ", DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY + DISP_BLINK);
}

static  void  TaskStartDisp (void)
{
    char   s[80];
    sprintf(s, "%5d", OSTaskCtr);                                  
    PC_DispStr(18, 22, s, DISP_FGND_YELLOW + DISP_BGND_BLUE);
    sprintf(s, "%3d", OSCPUUsage);                                 
    PC_DispStr(36, 22, s, DISP_FGND_YELLOW + DISP_BGND_BLUE);
    sprintf(s, "%5d", OSCtxSwCtr);                                 
    PC_DispStr(18, 23, s, DISP_FGND_YELLOW + DISP_BGND_BLUE);
}

static  void  TaskStartCreateTasks (void)
{
    INT8U i;
    INT8U err;
    MyStartTime = OSTimeGet(); 
    
    /* ?? 修正 2：時鐘任務，非週期任務，最後補上兩個 0 */
    OSTaskCreateExt(TaskClk, (void *)0, &TaskClkStk[TASK_STK_SIZE - 1], TASK_CLK_PRIO, TASK_CLK_ID, &TaskClkStk[0], TASK_STK_SIZE, (void *)0, OS_TASK_OPT_STK_CHK | OS_TASK_OPT_STK_CLR);

    /* 鎖定排程器，防止建立任務途中 EDF 打亂初始優先權 */
    OSSchedLock();

    for(i=0; i< NumberOfTasks; i++)
    {
       /* ?? 修正 3：週期性任務，將執行時間與週期時間精準帶入 */
       err = OSTaskCreateExt(PeriodicTask, (void *)i, &TaskStk[i][TASK_STK_SIZE-1], (PERIODIC_TASK_START_PRIO + PrioTbl[i]), (PERIODIC_TASK_START_ID + i), &TaskStk[i][0], TASK_STK_SIZE, &TaskExtraData[i], OS_TASK_OPT_STK_CHK | OS_TASK_OPT_STK_CLR);
       if (err != OS_NO_ERR) {
            printf("Task creation failed with error: %d\n", err); 
        }
    }
    OSSchedUnlock();
}

void  TaskClk (void *data)
{
    char s[40];
    data = data;
    for (;;) {
        PC_GetDateTime(s);
        PC_DispStr(60, 23, s, DISP_FGND_YELLOW + DISP_BGND_BLUE);
        OSTimeDly(OS_TICKS_PER_SEC);
    }
}

void  PeriodicTask (void *pdata)
{
    TASK_EXTRA_DATA *MyPtr; 
    char s[34];
    INT8U i;
    INT8U task_index = (INT8U)pdata;
    INT8U row_pos = 5 + task_index;
    INT8U count = 0;
    INT32U next_period_start;
    INT32U last_ctx_sw;
    
    MyPtr = OSTCBCur->OSTCBExtPtr;
    next_period_start = MyStartTime;

    for (;;) 
    {
        /* 1. 更新表格上的啟動資訊 */
        sprintf(s, "%10ld", OSTimeGet()); 
        PC_DispStr(15, row_pos, s, DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY); 
        sprintf(s, "%10ld", MyPtr->Deadline); 
        PC_DispStr(39, row_pos, s, DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);

        /* 2. 動態繪製下方的時間軸 Sequence */
        sprintf(s, "[T%1d]", task_index + 1);
        PC_DispStr(timeline_x, 15+timeline_y, s, DISP_FGND_YELLOW + DISP_BGND_BLUE);
        timeline_x += 4;
        if (timeline_x >= 76) {
            timeline_x = 0;
            timeline_y += 1;
            if (timeline_y > 4) {
                for (i = 0; i < timeline_y; i++)
                    PC_DispStr(0, 15+i, "                                                                                ", DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);
                timeline_y = 0;
            }
        }

        // 標記目前正在執行的週期任務是自己
        CurrentRunningPeriodicTask = task_index;

        /* 3. 執行任務模擬：扣除剩餘執行時間 */
        while(MyPtr->RemainTime > 0) {
            /* 讓 CPU 跑著，剩餘時間會由系統時鐘中斷自動扣除 */

            // 如果發現變數被改成別人的 Index，代表有其他的週期任務插隊並執行過了
            if (CurrentRunningPeriodicTask != task_index) {
                // 如果次數不同，代表我們被中斷後又重獲 CPU，再次輸出 Timeline
                sprintf(s, "[T%1d]", task_index + 1);
                PC_DispStr(timeline_x, 15+timeline_y, s, DISP_FGND_RED + DISP_BGND_BLUE);
                timeline_x += 4;
                if (timeline_x >= 76) {
                    timeline_x = 0;
                    timeline_y += 1;
                    if (timeline_y > 4) {
                        for (i = 0; i < timeline_y; i++)
                            PC_DispStr(0, 15+i, "                                                                                ", DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);
                        timeline_y = 0;
                    }
                }
                // 搶回 CPU 後，再次把變數標記回自己
                CurrentRunningPeriodicTask = task_index;
            }
        }
          
        /* 4. 任務執行完畢：記錄 End Time 欄位 */
        sprintf(s, "%10ld", MyPtr->EndTime);
        PC_DispStr(27, row_pos, s, DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);
        sprintf(s, "%d", ++count);
        PC_DispStr(76,  row_pos, s, DISP_FGND_BLACK + DISP_BGND_LIGHT_GRAY);

        /* 5. 準備下一個週期 */
        next_period_start += MyPtr->Period;
        MyPtr->Deadline = next_period_start + MyPtr->Period;
        MyPtr->RemainTime = MyPtr->ExecutionTime;

        /* 6. 延遲直到下一個週期開始 */
        if(next_period_start > OSTimeGet()) {
            OSTimeDly(next_period_start - OSTimeGet());
        }
    }
}