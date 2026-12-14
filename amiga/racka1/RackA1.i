
#line 25 "exec/types.h"
 typedef signed char INT8 ;
 typedef unsigned char UINT8 ;
 typedef signed short INT16 ;
 typedef unsigned short UINT16 ;
 typedef signed int INT32 ;
 typedef unsigned int UINT32 ;
 typedef signed long LONGLONG ;
 typedef unsigned long ULONGLONG ;


 typedef signed long LONG ;
 typedef unsigned long ULONG ;
 typedef signed short WORD ;
 typedef unsigned short UWORD ;
 typedef signed char BYTE ;
 typedef unsigned char UBYTE ;

 typedef signed char BOOL ;



 typedef char TEXT ;




 typedef void * APTR ;
 typedef void * PTR ;
 typedef const void * CPTR ;
 typedef const void * CONST_APTR ;
 typedef UBYTE * STRPTR ;
 typedef const UBYTE * CONST_STRPTR ;
#line 22 "exec/nodes.h"
 struct Node {
 struct Node * ln_Succ ;
 struct Node * ln_Pred ;
 UBYTE ln_Type ;
 BYTE ln_Pri ;
 char * ln_Name ;
 } ;


 struct MinNode {
 struct MinNode * mln_Succ ;
 struct MinNode * mln_Pred ;
 } ;
#line 19 "exec/memory.h"
 struct MemChunk {
 struct MemChunk * mc_Next ;
 ULONG mc_Bytes ;
 } ;




 struct MemHeader {
 struct Node mh_Node ;
 UWORD mh_Attributes ;
 struct MemChunk * mh_First ;
 APTR mh_Lower ;
 APTR mh_Upper ;
 ULONG mh_Free ;
 } ;




 struct MemEntry {
 union {
 ULONG meu_Reqs ;
 APTR meu_Addr ;
 } me_Un ;
 ULONG me_Length ;
 } ;









 struct MemList {
 struct Node ml_Node ;
 UWORD ml_NumEntries ;
 struct MemEntry ml_ME [ 1 ] ;
 } ;





























 struct MemHandlerData
 {
 ULONG memh_RequestSize ;
 ULONG memh_RequestFlags ;
 ULONG memh_Flags ;
 } ;
#line 20 "exec/lists.h"
 struct List {
 struct Node * lh_Head ;
 struct Node * lh_Tail ;
 struct Node * lh_TailPred ;
 UBYTE lh_Type ;
 UBYTE l_pad ;
 } ;




 struct MinList {
 struct MinNode * mlh_Head ;
 struct MinNode * mlh_Tail ;
 struct MinNode * mlh_TailPred ;
 } ;
#line 21 "exec/interrupts.h"
 struct Interrupt {
 struct Node is_Node ;
 APTR is_Data ;
 void ( * is_Code ) ( ) ;
 } ;


 struct IntVector {
 APTR iv_Data ;
 void ( * iv_Code ) ( ) ;
 struct Node * iv_Node ;
 } ;


 struct SoftIntList {
 struct List sh_List ;
 UWORD sh_Pad ;
 } ;
#line 26 "exec/tasks.h"
 struct Task {
 struct Node tc_Node ;
 UBYTE tc_Flags ;
 UBYTE tc_State ;
 BYTE tc_IDNestCnt ;
 BYTE tc_TDNestCnt ;
 ULONG tc_SigAlloc ;
 ULONG tc_SigWait ;
 ULONG tc_SigRecvd ;
 ULONG tc_SigExcept ;
 UWORD tc_TrapAlloc ;
 UWORD tc_TrapAble ;
 APTR tc_ExceptData ;
 APTR tc_ExceptCode ;
 APTR tc_TrapData ;
 APTR tc_TrapCode ;
 APTR tc_SPReg ;
 APTR tc_SPLower ;
 APTR tc_SPUpper ;
 void ( * tc_Switch ) ( ) ;
 void ( * tc_Launch ) ( ) ;
 struct List tc_MemEntry ;
 APTR tc_UserData ;
 } ;




 struct StackSwapStruct {
 APTR stk_Lower ;
 ULONG stk_Upper ;
 APTR stk_Pointer ;
 } ;
#line 27 "exec/ports.h"
 struct MsgPort {
 struct Node mp_Node ;
 UBYTE mp_Flags ;
 UBYTE mp_SigBit ;
 void * mp_SigTask ;
 struct List mp_MsgList ;
 } ;












 struct Message {
 struct Node mn_Node ;
 struct MsgPort * mn_ReplyPort ;
 UWORD mn_Length ;


 } ;
#line 33 "exec/semaphores.h"
 struct SemaphoreRequest
 {
 struct MinNode sr_Link ;
 struct Task * sr_Waiter ;
 } ;


 struct SignalSemaphore
 {
 struct Node ss_Link ;
 WORD ss_NestCount ;
 struct MinList ss_WaitQueue ;
 struct SemaphoreRequest ss_MultipleLink ;
 struct Task * ss_Owner ;
 WORD ss_QueueCount ;
 } ;


 struct SemaphoreMessage
 {
 struct Message ssm_Message ;
 struct SignalSemaphore * ssm_Semaphore ;
 } ;






 struct Semaphore
 {
 struct MsgPort sm_MsgPort ;
 WORD sm_Bids ;
 } ;
#line 33 "exec/libraries.h"
 struct Library {
 struct Node lib_Node ;
 UBYTE lib_Flags ;
 UBYTE lib_pad ;
 UWORD lib_NegSize ;
 UWORD lib_PosSize ;
 UWORD lib_Version ;
 UWORD lib_Revision ;
 APTR lib_IdString ;
 ULONG lib_Sum ;
 UWORD lib_OpenCnt ;
 } ;
#line 33 "exec/execbase.h"
 struct ExecBase {
 struct Library LibNode ;



 UWORD SoftVer ;
 WORD LowMemChkSum ;
 ULONG ChkBase ;
 APTR ColdCapture ;
 APTR CoolCapture ;
 APTR WarmCapture ;
 APTR SysStkUpper ;
 APTR SysStkLower ;
 ULONG MaxLocMem ;
 APTR DebugEntry ;
 APTR DebugData ;
 APTR AlertData ;
 APTR MaxExtMem ;

 UWORD ChkSum ;



 struct IntVector IntVects [ 16 ] ;



 struct Task * ThisTask ;

 ULONG IdleCount ;
 ULONG DispCount ;
 UWORD Quantum ;
 UWORD Elapsed ;
 UWORD SysFlags ;
 BYTE IDNestCnt ;
 BYTE TDNestCnt ;

 UWORD AttnFlags ;

 UWORD AttnResched ;
 APTR ResModules ;
 APTR TaskTrapCode ;
 APTR TaskExceptCode ;
 APTR TaskExitCode ;
 ULONG TaskSigAlloc ;
 UWORD TaskTrapAlloc ;




 struct List MemList ;
 struct List ResourceList ;
 struct List DeviceList ;
 struct List IntrList ;
 struct List LibList ;
 struct List PortList ;
 struct List TaskReady ;
 struct List TaskWait ;

 struct SoftIntList SoftInts [ 5 ] ;



 LONG LastAlert [ 4 ] ;











 UBYTE VBlankFrequency ;
 UBYTE PowerSupplyFrequency ;

 struct List SemaphoreList ;







 APTR KickMemPtr ;
 APTR KickTagPtr ;
 APTR KickCheckSum ;



 UWORD ex_Pad0 ;
 ULONG ex_LaunchPoint ;
 APTR ex_RamLibPrivate ;





 ULONG ex_EClockFrequency ;
 ULONG ex_CacheControl ;
 ULONG ex_TaskID ;

 ULONG ex_Reserved1 [ 5 ] ;

 APTR ex_MMULock ;

 ULONG ex_Reserved2 [ 3 ] ;






 struct MinList ex_MemHandlers ;
 APTR ex_MemHandler ;
 } ;
#line 52 "dos/dos.h"
 struct DateStamp {
 LONG ds_Days ;
 LONG ds_Minute ;
 LONG ds_Tick ;
 } ;




 struct FileInfoBlock {
 LONG fib_DiskKey ;
 LONG fib_DirEntryType ;

 TEXT fib_FileName [ 108 ] ;
 LONG fib_Protection ;
 LONG fib_EntryType ;
 LONG fib_Size ;
 LONG fib_NumBlocks ;
 struct DateStamp fib_Date ;
 TEXT fib_Comment [ 80 ] ;





 UWORD fib_OwnerUID ;
 UWORD fib_OwnerGID ;

 UBYTE fib_Reserved [ 32 ] ;
 } ;


















































 typedef long BPTR ;
 typedef long BSTR ;















 struct InfoData {
 LONG id_NumSoftErrors ;
 LONG id_UnitNumber ;
 LONG id_DiskState ;
 LONG id_NumBlocks ;
 LONG id_NumBlocksUsed ;
 LONG id_BytesPerBlock ;
 LONG id_DiskType ;
 BPTR id_VolumeNode ;
 LONG id_InUse ;
 } ;
#line 8 "proto/exec.h"
#pragma stdargs-on
#line 24 "exec/devices.h"
 struct Device {
 struct Library dd_Library ;
 } ;




 struct Unit {
 struct MsgPort unit_MsgPort ;

 UBYTE unit_flags ;
 UBYTE unit_pad ;
 UWORD unit_OpenCnt ;
 } ;
#line 17 "exec/io.h"
 struct IORequest {
 struct Message io_Message ;
 struct Device * io_Device ;
 struct Unit * io_Unit ;
 UWORD io_Command ;
 UBYTE io_Flags ;
 BYTE io_Error ;
 } ;

 struct IOStdReq {
 struct Message io_Message ;
 struct Device * io_Device ;
 struct Unit * io_Unit ;
 UWORD io_Command ;
 UBYTE io_Flags ;
 BYTE io_Error ;
 ULONG io_Actual ;
 ULONG io_Length ;
 APTR io_Data ;
 ULONG io_Offset ;
 } ;
#line 17 "exec/resident.h"
 struct Resident {
 UWORD rt_MatchWord ;
 struct Resident * rt_MatchTag ;
 APTR rt_EndSkip ;
 UBYTE rt_Flags ;
 UBYTE rt_Version ;
 UBYTE rt_Type ;
 BYTE rt_Pri ;
 char * rt_Name ;
 char * rt_IdString ;
 APTR rt_Init ;
 } ;
#line 45 "clib/exec_protos.h"
 ULONG Supervisor ( ULONG ( * userFunction ) ( ) ) ;


 void InitCode ( ULONG startClass , ULONG version ) ;
 void InitStruct ( CONST_APTR initTable , APTR memory , ULONG size ) ;
 struct Library * MakeLibrary ( CONST_APTR funcInit , CONST_APTR structInit , ULONG ( * libInit ) ( ) , ULONG dataSize , ULONG segList ) ;
 void MakeFunctions ( APTR target , CONST_APTR functionArray , ULONG funcDispBase ) ;
 struct Resident * FindResident ( CONST_STRPTR name ) ;
 APTR InitResident ( const struct Resident * resident , ULONG segList ) ;

 void Alert ( ULONG alertNum ) ;
 void Debug ( ULONG flags ) ;

 void Disable ( void ) ;
 void Enable ( void ) ;
 void Forbid ( void ) ;
 void Permit ( void ) ;
 ULONG SetSR ( ULONG newSR , ULONG mask ) ;
 APTR SuperState ( void ) ;
 void UserState ( APTR sysStack ) ;
 struct Interrupt * SetIntVector ( LONG intNumber , struct Interrupt * interrupt ) ;
 void AddIntServer ( LONG intNumber , struct Interrupt * interrupt ) ;
 void RemIntServer ( LONG intNumber , struct Interrupt * interrupt ) ;
 void Cause ( const struct Interrupt * interrupt ) ;

 APTR Allocate ( struct MemHeader * freeList , ULONG byteSize ) ;
 void Deallocate ( struct MemHeader * freeList , APTR memoryBlock , ULONG byteSize ) ;
 APTR AllocMem ( ULONG byteSize , ULONG requirements ) ;
 APTR AllocAbs ( ULONG byteSize , APTR location ) ;
 void FreeMem ( APTR memoryBlock , ULONG byteSize ) ;
 ULONG AvailMem ( ULONG requirements ) ;
 struct MemList * AllocEntry ( const struct MemList * entry ) ;
 void FreeEntry ( struct MemList * entry ) ;

 void Insert ( struct List * list , struct Node * node , struct Node * pred ) ;
 void InsertMinNode ( struct MinList * minlist , struct MinNode * minnode , struct MinNode * minpred ) ;
 void AddHead ( struct List * list , struct Node * node ) ;
 void AddHeadMinList ( struct MinList * minlist , struct MinNode * minnode ) ;
 void AddTail ( struct List * list , struct Node * node ) ;
 void AddTailMinList ( struct MinList * minlist , struct MinNode * minnode ) ;
 void Remove ( struct Node * node ) ;
 void RemoveMinNode ( struct MinNode * minnode ) ;
 struct Node * RemHead ( struct List * list ) ;
 struct MinNode * RemHeadMinList ( struct MinList * minlist ) ;
 struct Node * RemTail ( struct List * list ) ;
 struct MinNode * RemTailMinList ( struct MinList * minlist ) ;
 void Enqueue ( struct List * list , struct Node * node ) ;
 struct Node * FindName ( struct List * list , CONST_STRPTR name ) ;

 APTR AddTask ( struct Task * task , APTR initPC , APTR finalPC ) ;
 void RemTask ( struct Task * task ) ;
 struct Task * FindTask ( CONST_STRPTR name ) ;
 BYTE SetTaskPri ( struct Task * task , LONG priority ) ;
 ULONG SetSignal ( ULONG newSignals , ULONG signalSet ) ;
 ULONG SetExcept ( ULONG newSignals , ULONG signalSet ) ;
 ULONG Wait ( ULONG signalSet ) ;
 void Signal ( struct Task * task , ULONG signalSet ) ;
 BYTE AllocSignal ( LONG signalNum ) ;
 void FreeSignal ( LONG signalNum ) ;
 LONG AllocTrap ( LONG trapNum ) ;
 void FreeTrap ( LONG trapNum ) ;

 void AddPort ( struct MsgPort * port ) ;
 void RemPort ( struct MsgPort * port ) ;
 void PutMsg ( struct MsgPort * port , struct Message * message ) ;
 struct Message * GetMsg ( struct MsgPort * port ) ;
 void ReplyMsg ( struct Message * message ) ;
 struct Message * WaitPort ( struct MsgPort * port ) ;
 struct MsgPort * FindPort ( CONST_STRPTR name ) ;

 void AddLibrary ( struct Library * library ) ;
 void RemLibrary ( struct Library * library ) ;
 struct Library * OldOpenLibrary ( CONST_STRPTR libName ) ;
 void CloseLibrary ( struct Library * library ) ;
 APTR SetFunction ( struct Library * library , LONG funcOffset , ULONG ( * newFunction ) ( ) ) ;
 void SumLibrary ( struct Library * library ) ;

 void AddDevice ( struct Device * device ) ;
 void RemDevice ( struct Device * device ) ;
 BYTE OpenDevice ( CONST_STRPTR devName , ULONG unit , struct IORequest * ioRequest , ULONG flags ) ;
 void CloseDevice ( struct IORequest * ioRequest ) ;
 BYTE DoIO ( struct IORequest * ioRequest ) ;
 void SendIO ( struct IORequest * ioRequest ) ;
 struct IORequest * CheckIO ( const struct IORequest * ioRequest ) ;
 BYTE WaitIO ( struct IORequest * ioRequest ) ;
 void AbortIO ( struct IORequest * ioRequest ) ;

 void AddResource ( APTR resource ) ;
 void RemResource ( APTR resource ) ;
 APTR OpenResource ( CONST_STRPTR resName ) ;


 APTR RawDoFmt ( CONST_STRPTR formatString , APTR dataStream , void ( * putChProc ) ( ) , APTR putChData ) ;
 ULONG GetCC ( void ) ;
 ULONG TypeOfMem ( CONST_APTR address ) ;
 ULONG Procure ( struct SignalSemaphore * sigSem , struct SemaphoreMessage * bidMsg ) ;
 void Vacate ( struct SignalSemaphore * sigSem , struct SemaphoreMessage * bidMsg ) ;
 struct Library * OpenLibrary ( CONST_STRPTR libName , ULONG version ) ;


 void InitSemaphore ( struct SignalSemaphore * sigSem ) ;
 void ObtainSemaphore ( struct SignalSemaphore * sigSem ) ;
 void ReleaseSemaphore ( struct SignalSemaphore * sigSem ) ;
 ULONG AttemptSemaphore ( struct SignalSemaphore * sigSem ) ;
 void ObtainSemaphoreList ( struct List * sigSem ) ;
 void ReleaseSemaphoreList ( struct List * sigSem ) ;
 struct SignalSemaphore * FindSemaphore ( CONST_STRPTR name ) ;
 void AddSemaphore ( struct SignalSemaphore * sigSem ) ;
 void RemSemaphore ( struct SignalSemaphore * sigSem ) ;

 ULONG SumKickData ( void ) ;

 void AddMemList ( ULONG size , ULONG attributes , LONG pri , APTR base , STRPTR name ) ;
 void CopyMem ( CONST_APTR source , APTR dest , ULONG size ) ;
 void CopyMemQuick ( CONST_APTR source , APTR dest , ULONG size ) ;


 void CacheClearU ( void ) ;
 void CacheClearE ( APTR address , ULONG length , ULONG caches ) ;
 ULONG CacheControl ( ULONG cacheBits , ULONG cacheMask ) ;

 APTR CreateIORequest ( struct MsgPort * port , ULONG size ) ;
 void DeleteIORequest ( APTR iorequest ) ;
 struct MsgPort * CreateMsgPort ( void ) ;
 void DeleteMsgPort ( struct MsgPort * port ) ;
 void ObtainSemaphoreShared ( struct SignalSemaphore * sigSem ) ;

 APTR AllocVec ( ULONG byteSize , ULONG requirements ) ;
 void FreeVec ( APTR memoryBlock ) ;

 APTR CreatePool ( ULONG requirements , ULONG puddleSize , ULONG threshSize ) ;
 void DeletePool ( APTR poolHeader ) ;
 APTR AllocPooled ( APTR poolHeader , ULONG memSize ) ;
 void FreePooled ( APTR poolHeader , APTR memory , ULONG memSize ) ;

 ULONG AttemptSemaphoreShared ( struct SignalSemaphore * sigSem ) ;
 void ColdReboot ( void ) ;
 void StackSwap ( struct StackSwapStruct * newStack ) ;


 APTR CachePreDMA ( CONST_APTR address , ULONG * length , ULONG flags ) ;
 void CachePostDMA ( CONST_APTR address , ULONG * length , ULONG flags ) ;



 void AddMemHandler ( struct Interrupt * memhand ) ;
 void RemMemHandler ( struct Interrupt * memhand ) ;

 ULONG ObtainQuickVector ( APTR interruptCode ) ;


 void NewMinList ( struct MinList * minlist ) ;
#line 10 "proto/exec.h"
#pragma stdargs-off



 extern struct ExecBase * SysBase ;
#line 8 "inline/exec_protos.h"
 ULONG __Supervisor ( __reg ( "a6" ) void * , __reg ( "a5" ) ULONG ( * userFunction ) ( ) ) = "\tjsr\t-30(a6)" ;


 void __InitCode ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG startClass , __reg ( "d1" ) ULONG version ) = "\tjsr\t-72(a6)" ;


 void __InitStruct ( __reg ( "a6" ) void * , __reg ( "a1" ) CONST_APTR initTable , __reg ( "a2" ) APTR memory , __reg ( "d0" ) ULONG size ) = "\tjsr\t-78(a6)" ;


 struct Library * __MakeLibrary ( __reg ( "a6" ) void * , __reg ( "a0" ) CONST_APTR funcInit , __reg ( "a1" ) CONST_APTR structInit , __reg ( "a2" ) ULONG ( * libInit ) ( ) , __reg ( "d0" ) ULONG dataSize , __reg ( "d1" ) ULONG segList ) = "\tjsr\t-84(a6)" ;


 void __MakeFunctions ( __reg ( "a6" ) void * , __reg ( "a0" ) APTR target , __reg ( "a1" ) CONST_APTR functionArray , __reg ( "a2" ) void * funcDispBase ) = "\tjsr\t-90(a6)" ;


 struct Resident * __FindResident ( __reg ( "a6" ) void * , __reg ( "a1" ) CONST_STRPTR name ) = "\tjsr\t-96(a6)" ;


 APTR __InitResident ( __reg ( "a6" ) void * , __reg ( "a1" ) const struct Resident * resident , __reg ( "d1" ) ULONG segList ) = "\tjsr\t-102(a6)" ;


 void __Alert ( __reg ( "a6" ) void * , __reg ( "d7" ) ULONG alertNum ) = "\tjsr\t-108(a6)" ;


 void __Debug ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG flags ) = "\tjsr\t-114(a6)" ;


 void __Disable ( __reg ( "a6" ) void * ) = "\tjsr\t-120(a6)" ;


 void __Enable ( __reg ( "a6" ) void * ) = "\tjsr\t-126(a6)" ;


 void __Forbid ( __reg ( "a6" ) void * ) = "\tjsr\t-132(a6)" ;


 void __Permit ( __reg ( "a6" ) void * ) = "\tjsr\t-138(a6)" ;


 ULONG __SetSR ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG newSR , __reg ( "d1" ) ULONG mask ) = "\tjsr\t-144(a6)" ;


 APTR __SuperState ( __reg ( "a6" ) void * ) = "\tjsr\t-150(a6)" ;


 void __UserState ( __reg ( "a6" ) void * , __reg ( "d0" ) APTR sysStack ) = "\tjsr\t-156(a6)" ;


 struct Interrupt * __SetIntVector ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG intNumber , __reg ( "a1" ) struct Interrupt * interrupt ) = "\tjsr\t-162(a6)" ;


 void __AddIntServer ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG intNumber , __reg ( "a1" ) struct Interrupt * interrupt ) = "\tjsr\t-168(a6)" ;


 void __RemIntServer ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG intNumber , __reg ( "a1" ) struct Interrupt * interrupt ) = "\tjsr\t-174(a6)" ;


 void __Cause ( __reg ( "a6" ) void * , __reg ( "a1" ) const struct Interrupt * interrupt ) = "\tjsr\t-180(a6)" ;


 APTR __Allocate ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MemHeader * freeList , __reg ( "d0" ) ULONG byteSize ) = "\tjsr\t-186(a6)" ;


 void __Deallocate ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MemHeader * freeList , __reg ( "a1" ) APTR memoryBlock , __reg ( "d0" ) ULONG byteSize ) = "\tjsr\t-192(a6)" ;


 APTR __AllocMem ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG byteSize , __reg ( "d1" ) ULONG requirements ) = "\tjsr\t-198(a6)" ;


 APTR __AllocAbs ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG byteSize , __reg ( "a1" ) APTR location ) = "\tjsr\t-204(a6)" ;


 void __FreeMem ( __reg ( "a6" ) void * , __reg ( "a1" ) APTR memoryBlock , __reg ( "d0" ) ULONG byteSize ) = "\tjsr\t-210(a6)" ;


 ULONG __AvailMem ( __reg ( "a6" ) void * , __reg ( "d1" ) ULONG requirements ) = "\tjsr\t-216(a6)" ;


 struct MemList * __AllocEntry ( __reg ( "a6" ) void * , __reg ( "a0" ) const struct MemList * entry ) = "\tjsr\t-222(a6)" ;


 void __FreeEntry ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MemList * entry ) = "\tjsr\t-228(a6)" ;


 void __Insert ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * list , __reg ( "a1" ) struct Node * node , __reg ( "a2" ) struct Node * pred ) = "\tjsr\t-234(a6)" ;


 void __InsertMinNode ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MinList * minlist , __reg ( "a1" ) struct MinNode * minnode , __reg ( "a2" ) struct MinNode * minpred ) = "\tjsr\t-234(a6)" ;


 void __AddHead ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * list , __reg ( "a1" ) struct Node * node ) = "\tjsr\t-240(a6)" ;


 void __AddHeadMinList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MinList * minlist , __reg ( "a1" ) struct MinNode * minnode ) = "\tjsr\t-240(a6)" ;


 void __AddTail ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * list , __reg ( "a1" ) struct Node * node ) = "\tjsr\t-246(a6)" ;


 void __AddTailMinList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MinList * minlist , __reg ( "a1" ) struct MinNode * minnode ) = "\tjsr\t-246(a6)" ;


 void __Remove ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Node * node ) = "\tjsr\t-252(a6)" ;


 void __RemoveMinNode ( __reg ( "a6" ) void * , __reg ( "a1" ) struct MinNode * minnode ) = "\tjsr\t-252(a6)" ;


 struct Node * __RemHead ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * list ) = "\tjsr\t-258(a6)" ;


 struct MinNode * __RemHeadMinList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MinList * minlist ) = "\tjsr\t-258(a6)" ;


 struct Node * __RemTail ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * list ) = "\tjsr\t-264(a6)" ;


 struct MinNode * __RemTailMinList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MinList * minlist ) = "\tjsr\t-264(a6)" ;


 void __Enqueue ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * list , __reg ( "a1" ) struct Node * node ) = "\tjsr\t-270(a6)" ;


 struct Node * __FindName ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * list , __reg ( "a1" ) CONST_STRPTR name ) = "\tjsr\t-276(a6)" ;


 APTR __AddTask ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Task * task , __reg ( "a2" ) APTR initPC , __reg ( "a3" ) APTR finalPC ) = "\tjsr\t-282(a6)" ;


 void __RemTask ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Task * task ) = "\tjsr\t-288(a6)" ;


 struct Task * __FindTask ( __reg ( "a6" ) void * , __reg ( "a1" ) CONST_STRPTR name ) = "\tjsr\t-294(a6)" ;


 BYTE __SetTaskPri ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Task * task , __reg ( "d0" ) LONG priority ) = "\tjsr\t-300(a6)" ;


 ULONG __SetSignal ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG newSignals , __reg ( "d1" ) ULONG signalSet ) = "\tjsr\t-306(a6)" ;


 ULONG __SetExcept ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG newSignals , __reg ( "d1" ) ULONG signalSet ) = "\tjsr\t-312(a6)" ;


 ULONG __Wait ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG signalSet ) = "\tjsr\t-318(a6)" ;


 void __Signal ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Task * task , __reg ( "d0" ) ULONG signalSet ) = "\tjsr\t-324(a6)" ;


 BYTE __AllocSignal ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG signalNum ) = "\tjsr\t-330(a6)" ;


 void __FreeSignal ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG signalNum ) = "\tjsr\t-336(a6)" ;


 LONG __AllocTrap ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG trapNum ) = "\tjsr\t-342(a6)" ;


 void __FreeTrap ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG trapNum ) = "\tjsr\t-348(a6)" ;


 void __AddPort ( __reg ( "a6" ) void * , __reg ( "a1" ) struct MsgPort * port ) = "\tjsr\t-354(a6)" ;


 void __RemPort ( __reg ( "a6" ) void * , __reg ( "a1" ) struct MsgPort * port ) = "\tjsr\t-360(a6)" ;


 void __PutMsg ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MsgPort * port , __reg ( "a1" ) struct Message * message ) = "\tjsr\t-366(a6)" ;


 struct Message * __GetMsg ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MsgPort * port ) = "\tjsr\t-372(a6)" ;


 void __ReplyMsg ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Message * message ) = "\tjsr\t-378(a6)" ;


 struct Message * __WaitPort ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MsgPort * port ) = "\tjsr\t-384(a6)" ;


 struct MsgPort * __FindPort ( __reg ( "a6" ) void * , __reg ( "a1" ) CONST_STRPTR name ) = "\tjsr\t-390(a6)" ;


 void __AddLibrary ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Library * library ) = "\tjsr\t-396(a6)" ;


 void __RemLibrary ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Library * library ) = "\tjsr\t-402(a6)" ;


 struct Library * __OldOpenLibrary ( __reg ( "a6" ) void * , __reg ( "a1" ) CONST_STRPTR libName ) = "\tjsr\t-408(a6)" ;


 void __CloseLibrary ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Library * library ) = "\tjsr\t-414(a6)" ;


 APTR __SetFunction ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Library * library , __reg ( "a0" ) void * funcOffset , __reg ( "d0" ) ULONG ( * newFunction ) ( ) ) = "\tjsr\t-420(a6)" ;


 void __SumLibrary ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Library * library ) = "\tjsr\t-426(a6)" ;


 void __AddDevice ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Device * device ) = "\tjsr\t-432(a6)" ;


 void __RemDevice ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Device * device ) = "\tjsr\t-438(a6)" ;


 BYTE __OpenDevice ( __reg ( "a6" ) void * , __reg ( "a0" ) CONST_STRPTR devName , __reg ( "d0" ) ULONG unit , __reg ( "a1" ) struct IORequest * ioRequest , __reg ( "d1" ) ULONG flags ) = "\tjsr\t-444(a6)" ;


 void __CloseDevice ( __reg ( "a6" ) void * , __reg ( "a1" ) struct IORequest * ioRequest ) = "\tjsr\t-450(a6)" ;


 BYTE __DoIO ( __reg ( "a6" ) void * , __reg ( "a1" ) struct IORequest * ioRequest ) = "\tjsr\t-456(a6)" ;


 void __SendIO ( __reg ( "a6" ) void * , __reg ( "a1" ) struct IORequest * ioRequest ) = "\tjsr\t-462(a6)" ;


 struct IORequest * __CheckIO ( __reg ( "a6" ) void * , __reg ( "a1" ) const struct IORequest * ioRequest ) = "\tjsr\t-468(a6)" ;


 BYTE __WaitIO ( __reg ( "a6" ) void * , __reg ( "a1" ) struct IORequest * ioRequest ) = "\tjsr\t-474(a6)" ;


 void __AbortIO ( __reg ( "a6" ) void * , __reg ( "a1" ) struct IORequest * ioRequest ) = "\tjsr\t-480(a6)" ;


 void __AddResource ( __reg ( "a6" ) void * , __reg ( "a1" ) APTR resource ) = "\tjsr\t-486(a6)" ;


 void __RemResource ( __reg ( "a6" ) void * , __reg ( "a1" ) APTR resource ) = "\tjsr\t-492(a6)" ;


 APTR __OpenResource ( __reg ( "a6" ) void * , __reg ( "a1" ) CONST_STRPTR resName ) = "\tjsr\t-498(a6)" ;


 APTR __RawDoFmt ( __reg ( "a6" ) void * , __reg ( "a0" ) CONST_STRPTR formatString , __reg ( "a1" ) APTR dataStream , __reg ( "a2" ) void ( * putChProc ) ( ) , __reg ( "a3" ) APTR putChData ) = "\tjsr\t-522(a6)" ;


 ULONG __GetCC ( __reg ( "a6" ) void * ) = "\tjsr\t-528(a6)" ;


 ULONG __TypeOfMem ( __reg ( "a6" ) void * , __reg ( "a1" ) CONST_APTR address ) = "\tjsr\t-534(a6)" ;


 ULONG __Procure ( __reg ( "a6" ) void * , __reg ( "a0" ) struct SignalSemaphore * sigSem , __reg ( "a1" ) struct SemaphoreMessage * bidMsg ) = "\tjsr\t-540(a6)" ;


 void __Vacate ( __reg ( "a6" ) void * , __reg ( "a0" ) struct SignalSemaphore * sigSem , __reg ( "a1" ) struct SemaphoreMessage * bidMsg ) = "\tjsr\t-546(a6)" ;


 struct Library * __OpenLibrary ( __reg ( "a6" ) void * , __reg ( "a1" ) CONST_STRPTR libName , __reg ( "d0" ) ULONG version ) = "\tjsr\t-552(a6)" ;


 void __InitSemaphore ( __reg ( "a6" ) void * , __reg ( "a0" ) struct SignalSemaphore * sigSem ) = "\tjsr\t-558(a6)" ;


 void __ObtainSemaphore ( __reg ( "a6" ) void * , __reg ( "a0" ) struct SignalSemaphore * sigSem ) = "\tjsr\t-564(a6)" ;


 void __ReleaseSemaphore ( __reg ( "a6" ) void * , __reg ( "a0" ) struct SignalSemaphore * sigSem ) = "\tjsr\t-570(a6)" ;


 ULONG __AttemptSemaphore ( __reg ( "a6" ) void * , __reg ( "a0" ) struct SignalSemaphore * sigSem ) = "\tjsr\t-576(a6)" ;


 void __ObtainSemaphoreList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * sigSem ) = "\tjsr\t-582(a6)" ;


 void __ReleaseSemaphoreList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * sigSem ) = "\tjsr\t-588(a6)" ;


 struct SignalSemaphore * __FindSemaphore ( __reg ( "a6" ) void * , __reg ( "a1" ) CONST_STRPTR name ) = "\tjsr\t-594(a6)" ;


 void __AddSemaphore ( __reg ( "a6" ) void * , __reg ( "a1" ) struct SignalSemaphore * sigSem ) = "\tjsr\t-600(a6)" ;


 void __RemSemaphore ( __reg ( "a6" ) void * , __reg ( "a1" ) struct SignalSemaphore * sigSem ) = "\tjsr\t-606(a6)" ;


 ULONG __SumKickData ( __reg ( "a6" ) void * ) = "\tjsr\t-612(a6)" ;


 void __AddMemList ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG size , __reg ( "d1" ) ULONG attributes , __reg ( "d2" ) LONG pri , __reg ( "a0" ) APTR base , __reg ( "a1" ) STRPTR name ) = "\tjsr\t-618(a6)" ;


 void __CopyMem ( __reg ( "a6" ) void * , __reg ( "a0" ) CONST_APTR source , __reg ( "a1" ) APTR dest , __reg ( "d0" ) ULONG size ) = "\tjsr\t-624(a6)" ;


 void __CopyMemQuick ( __reg ( "a6" ) void * , __reg ( "a0" ) CONST_APTR source , __reg ( "a1" ) APTR dest , __reg ( "d0" ) ULONG size ) = "\tjsr\t-630(a6)" ;


 void __CacheClearU ( __reg ( "a6" ) void * ) = "\tjsr\t-636(a6)" ;


 void __CacheClearE ( __reg ( "a6" ) void * , __reg ( "a0" ) APTR address , __reg ( "d0" ) ULONG length , __reg ( "d1" ) ULONG caches ) = "\tjsr\t-642(a6)" ;


 ULONG __CacheControl ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG cacheBits , __reg ( "d1" ) ULONG cacheMask ) = "\tjsr\t-648(a6)" ;


 APTR __CreateIORequest ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MsgPort * port , __reg ( "d0" ) ULONG size ) = "\tjsr\t-654(a6)" ;


 void __DeleteIORequest ( __reg ( "a6" ) void * , __reg ( "a0" ) APTR iorequest ) = "\tjsr\t-660(a6)" ;


 struct MsgPort * __CreateMsgPort ( __reg ( "a6" ) void * ) = "\tjsr\t-666(a6)" ;


 void __DeleteMsgPort ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MsgPort * port ) = "\tjsr\t-672(a6)" ;


 void __ObtainSemaphoreShared ( __reg ( "a6" ) void * , __reg ( "a0" ) struct SignalSemaphore * sigSem ) = "\tjsr\t-678(a6)" ;


 APTR __AllocVec ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG byteSize , __reg ( "d1" ) ULONG requirements ) = "\tjsr\t-684(a6)" ;


 void __FreeVec ( __reg ( "a6" ) void * , __reg ( "a1" ) APTR memoryBlock ) = "\tjsr\t-690(a6)" ;


 APTR __CreatePool ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG requirements , __reg ( "d1" ) ULONG puddleSize , __reg ( "d2" ) ULONG threshSize ) = "\tjsr\t-696(a6)" ;


 void __DeletePool ( __reg ( "a6" ) void * , __reg ( "a0" ) APTR poolHeader ) = "\tjsr\t-702(a6)" ;


 APTR __AllocPooled ( __reg ( "a6" ) void * , __reg ( "a0" ) APTR poolHeader , __reg ( "d0" ) ULONG memSize ) = "\tjsr\t-708(a6)" ;


 void __FreePooled ( __reg ( "a6" ) void * , __reg ( "a0" ) APTR poolHeader , __reg ( "a1" ) APTR memory , __reg ( "d0" ) ULONG memSize ) = "\tjsr\t-714(a6)" ;


 ULONG __AttemptSemaphoreShared ( __reg ( "a6" ) void * , __reg ( "a0" ) struct SignalSemaphore * sigSem ) = "\tjsr\t-720(a6)" ;


 void __ColdReboot ( __reg ( "a6" ) void * ) = "\tjsr\t-726(a6)" ;


 void __StackSwap ( __reg ( "a6" ) void * , __reg ( "a0" ) struct StackSwapStruct * newStack ) = "\tjsr\t-732(a6)" ;


 APTR __CachePreDMA ( __reg ( "a6" ) void * , __reg ( "a0" ) CONST_APTR address , __reg ( "a1" ) ULONG * length , __reg ( "d0" ) ULONG flags ) = "\tjsr\t-762(a6)" ;


 void __CachePostDMA ( __reg ( "a6" ) void * , __reg ( "a0" ) CONST_APTR address , __reg ( "a1" ) ULONG * length , __reg ( "d0" ) ULONG flags ) = "\tjsr\t-768(a6)" ;


 void __AddMemHandler ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Interrupt * memhand ) = "\tjsr\t-774(a6)" ;


 void __RemMemHandler ( __reg ( "a6" ) void * , __reg ( "a1" ) struct Interrupt * memhand ) = "\tjsr\t-780(a6)" ;


 ULONG __ObtainQuickVector ( __reg ( "a6" ) void * , __reg ( "a0" ) APTR interruptCode ) = "\tjsr\t-786(a6)" ;


 void __NewMinList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct MinList * minlist ) = "\tjsr\t-828(a6)" ;
#line 8 "proto/dos.h"
#pragma stdargs-on
#line 32 "devices/timer.h"
 struct TimeVal {
 ULONG tv_secs ;
 ULONG tv_micro ;
 } ;

 struct TimeRequest {
 struct IORequest tr_node ;
 struct TimeVal tr_time ;
 } ;

































 struct timeval {
 ULONG tv_secs ;
 ULONG tv_micro ;
 } ;

 struct timerequest {
 struct IORequest tr_node ;
 struct timeval tr_time ;
 } ;

 typedef struct timeval TimeVal_Type ;
 typedef struct timerequest TimeRequest_Type ;















 struct EClockVal {
 ULONG ev_hi ;
 ULONG ev_lo ;
 } ;
#line 40 "dos/dosextens.h"
 struct Process {
 struct Task pr_Task ;
 struct MsgPort pr_MsgPort ;
 WORD pr_Pad ;
 BPTR pr_SegList ;
 LONG pr_StackSize ;
 APTR pr_GlobVec ;
 LONG pr_TaskNum ;
 BPTR pr_StackBase ;
 LONG pr_Result2 ;
 BPTR pr_CurrentDir ;
 BPTR pr_CIS ;
 BPTR pr_COS ;
 APTR pr_ConsoleTask ;
 APTR pr_FileSystemTask ;
 BPTR pr_CLI ;
 APTR pr_ReturnAddr ;
 APTR pr_PktWait ;
 APTR pr_WindowPtr ;


 BPTR pr_HomeDir ;
 LONG pr_Flags ;
 void ( * pr_ExitCode ) ( ) ;
 LONG pr_ExitData ;
 STRPTR pr_Arguments ;
 struct MinList pr_LocalVars ;
 ULONG pr_ShellPrivate ;
 BPTR pr_CES ;
 } ;
























 struct FileHandle {
 struct Message * fh_Link ;
 struct MsgPort * fh_Port ;

 struct MsgPort * fh_Type ;

 BPTR fh_Buf ;
 LONG fh_Pos ;
 LONG fh_End ;
 LONG fh_Funcs ;

 LONG fh_Func2 ;
 LONG fh_Func3 ;
 LONG fh_Args ;

 LONG fh_Arg2 ;
 } ;



 struct DosPacket {
 struct Message * dp_Link ;
 struct MsgPort * dp_Port ;

 LONG dp_Type ;


 LONG dp_Res1 ;



 LONG dp_Res2 ;






 LONG dp_Arg1 ;
 LONG dp_Arg2 ;
 LONG dp_Arg3 ;
 LONG dp_Arg4 ;
 LONG dp_Arg5 ;
 LONG dp_Arg6 ;
 LONG dp_Arg7 ;
 } ;





 struct StandardPacket {
 struct Message sp_Msg ;
 struct DosPacket sp_Pkt ;
 } ;




















































































 struct ErrorString {
 LONG * estr_Nums ;
 STRPTR estr_Strings ;
 } ;






 struct DosLibrary {
 struct Library dl_lib ;
 struct RootNode * dl_Root ;
 APTR dl_GV ;
 LONG dl_A2 ;
 LONG dl_A5 ;
 LONG dl_A6 ;
 struct ErrorString * dl_Errors ;
 struct timerequest * dl_TimeReq ;
 struct Library * dl_UtilityBase ;
 struct Library * dl_IntuitionBase ;
 } ;



 struct RootNode {
 BPTR rn_TaskArray ;


 BPTR rn_ConsoleSegment ;
 struct DateStamp rn_Time ;
 LONG rn_RestartSeg ;
 BPTR rn_Info ;
 BPTR rn_FileHandlerSegment ;
 struct MinList rn_CliList ;

 struct MsgPort * rn_BootProc ;
 BPTR rn_ShellSegment ;
 LONG rn_Flags ;
 } ;







 struct CliProcList {
 struct MinNode cpl_Node ;
 LONG cpl_First ;
 struct MsgPort * * cpl_Array ;




 } ;

 struct DosInfo {
 BPTR di_McName ;

 BPTR di_DevInfo ;
 BPTR di_Devices ;
 BPTR di_Handlers ;
 APTR di_NetHand ;
 struct SignalSemaphore di_DevLock ;
 struct SignalSemaphore di_EntryLock ;
 struct SignalSemaphore di_DeleteLock ;
 } ;




 struct Segment {
 BPTR seg_Next ;
 LONG seg_UC ;
 BPTR seg_Seg ;
 UBYTE seg_Name [ 4 ] ;
 } ;









 struct CommandLineInterface {
 LONG cli_Result2 ;
 BSTR cli_SetName ;
 BPTR cli_CommandDir ;
 LONG cli_ReturnCode ;
 BSTR cli_CommandName ;
 LONG cli_FailLevel ;
 BSTR cli_Prompt ;
 BPTR cli_StandardInput ;
 BPTR cli_CurrentInput ;
 BSTR cli_CommandFile ;
 LONG cli_Interactive ;
 LONG cli_Background ;
 BPTR cli_CurrentOutput ;
 LONG cli_DefaultStack ;
 BPTR cli_StandardOutput ;
 BPTR cli_Module ;
 } ;










 struct DeviceList {
 BPTR dl_Next ;
 LONG dl_Type ;
 struct MsgPort * dl_Task ;
 BPTR dl_Lock ;
 struct DateStamp dl_VolumeDate ;
 BPTR dl_LockList ;
 LONG dl_DiskType ;
 LONG dl_unused ;
 BSTR dl_Name ;
 } ;



 struct DevInfo {
 BPTR dvi_Next ;
 LONG dvi_Type ;
 APTR dvi_Task ;
 BPTR dvi_Lock ;
 BSTR dvi_Handler ;
 LONG dvi_StackSize ;
 LONG dvi_Priority ;
 LONG dvi_Startup ;
 BPTR dvi_SegList ;
 BPTR dvi_GlobVec ;
 BSTR dvi_Name ;
 } ;



 struct DosList {
 BPTR dol_Next ;
 LONG dol_Type ;
 struct MsgPort * dol_Task ;
 BPTR dol_Lock ;
 union {
 struct {
 BSTR dol_Handler ;
 LONG dol_StackSize ;
 LONG dol_Priority ;
 ULONG dol_Startup ;
 BPTR dol_SegList ;
 BPTR dol_GlobVec ;


 } dol_handler ;

 struct {
 struct DateStamp dol_VolumeDate ;
 BPTR dol_LockList ;
 LONG dol_DiskType ;
 } dol_volume ;

 struct {
 STRPTR dol_AssignName ;
 struct AssignList * dol_List ;
 } dol_assign ;

 } dol_misc ;

 BSTR dol_Name ;
 } ;



 struct AssignList {
 struct AssignList * al_Next ;
 BPTR al_Lock ;
 } ;










 struct DevProc {
 struct MsgPort * dvp_Port ;
 BPTR dvp_Lock ;
 ULONG dvp_Flags ;
 struct DosList * dvp_DevNode ;
 } ;





























 struct FileLock {
 BPTR fl_Link ;
 LONG fl_Key ;
 LONG fl_Access ;
 struct MsgPort * fl_Task ;
 BPTR fl_Volume ;
 } ;
#line 26 "dos/record.h"
 struct RecordLock {
 BPTR rec_FH ;
 ULONG rec_Offset ;
 ULONG rec_Length ;
 ULONG rec_Mode ;
 } ;
#line 55 "dos/rdargs.h"
 struct CSource {
 STRPTR CS_Buffer ;
 LONG CS_Length ;
 LONG CS_CurChr ;
 } ;































 struct RDArgs {
 struct CSource RDA_Source ;
 LONG RDA_DAList ;
 STRPTR RDA_Buffer ;
 LONG RDA_BufSiz ;
 STRPTR RDA_ExtHelp ;
 LONG RDA_Flags ;
 } ;
#line 49 "dos/dosasl.h"
 struct AnchorPath {
 struct AChain * ap_Base ;

 struct AChain * ap_Last ;

 LONG ap_BreakBits ;
 LONG ap_FoundBreak ;
 BYTE ap_Flags ;
 BYTE ap_Reserved ;
 WORD ap_Strlen ;

 struct FileInfoBlock ap_Info ;
 TEXT ap_Buf [ 1 ] ;

 } ;
































 struct AChain {
 struct AChain * an_Child ;
 struct AChain * an_Parent ;
 BPTR an_Lock ;
 struct FileInfoBlock an_Info ;
 BYTE an_Flags ;
 TEXT an_String [ 1 ] ;
 } ;
#line 21 "dos/var.h"
 struct LocalVar {
 struct Node lv_Node ;
 UWORD lv_Flags ;
 STRPTR lv_Value ;
 ULONG lv_Len ;
 } ;
#line 33 "dos/notify.h"
 struct NotifyMessage {
 struct Message nm_ExecMessage ;
 ULONG nm_Class ;
 UWORD nm_Code ;
 struct NotifyRequest * nm_NReq ;
 ULONG nm_DoNotTouch ;
 ULONG nm_DoNotTouch2 ;
 } ;




 struct NotifyRequest {
 STRPTR nr_Name ;
 STRPTR nr_FullName ;
 ULONG nr_UserData ;
 ULONG nr_Flags ;

 union {

 struct {
 struct MsgPort * nr_Port ;
 } nr_Msg ;

 struct {
 struct Task * nr_Task ;
 UBYTE nr_SignalNum ;
 UBYTE nr_pad [ 3 ] ;
 } nr_Signal ;
 } nr_stuff ;

 ULONG nr_Reserved [ 4 ] ;


 ULONG nr_MsgCount ;
 struct MsgPort * nr_Handler ;
 } ;
#line 23 "dos/datetime.h"
 struct DateTime
 {
 struct DateStamp dat_Stamp ;
 UBYTE dat_Format ;
 UBYTE dat_Flags ;
 STRPTR dat_StrDay ;
 STRPTR dat_StrDate ;
 STRPTR dat_StrTime ;
 } ;
#line 27 "utility/hooks.h"
 struct Hook
 {
 struct MinNode h_MinNode ;
 ULONG ( * h_Entry ) ( ) ;
 ULONG ( * h_SubEntry ) ( ) ;
 APTR h_Data ;
 } ;




 typedef unsigned long ( * HOOKFUNC ) ( ) ;
#line 38 "dos/exall.h"
 struct ExAllData {
 struct ExAllData * ed_Next ;
 STRPTR ed_Name ;
 LONG ed_Type ;
 ULONG ed_Size ;
 ULONG ed_Prot ;
 ULONG ed_Days ;
 ULONG ed_Mins ;
 ULONG ed_Ticks ;
 STRPTR ed_Comment ;
 UWORD ed_OwnerUID ;
 UWORD ed_OwnerGID ;
 } ;












 struct ExAllControl {
 ULONG eac_Entries ;
 ULONG eac_LastKey ;
 STRPTR eac_MatchString ;
 struct Hook * eac_MatchFunc ;
 } ;
#line 29 "utility/tagitem.h"
 typedef ULONG Tag ;

 struct TagItem
 {
 Tag ti_Tag ;
 ULONG ti_Data ;
 } ;
#line 44 "clib/dos_protos.h"
 BPTR Open ( CONST_STRPTR name , LONG accessMode ) ;
 LONG Close ( BPTR file ) ;
 LONG Read ( BPTR file , APTR buffer , LONG length ) ;
 LONG Write ( BPTR file , CONST_APTR buffer , LONG length ) ;
 BPTR Input ( void ) ;
 BPTR Output ( void ) ;
 LONG Seek ( BPTR file , LONG position , LONG offset ) ;
 LONG DeleteFile ( CONST_STRPTR name ) ;
 LONG Rename ( CONST_STRPTR oldName , CONST_STRPTR newName ) ;
 BPTR Lock ( CONST_STRPTR name , LONG type ) ;
 void UnLock ( BPTR lock ) ;
 BPTR DupLock ( BPTR lock ) ;
 LONG Examine ( BPTR lock , struct FileInfoBlock * fileInfoBlock ) ;
 LONG ExNext ( BPTR lock , struct FileInfoBlock * fileInfoBlock ) ;
 LONG Info ( BPTR lock , struct InfoData * parameterBlock ) ;
 BPTR CreateDir ( CONST_STRPTR name ) ;
 BPTR CurrentDir ( BPTR lock ) ;
 LONG IoErr ( void ) ;
 struct MsgPort * CreateProc ( CONST_STRPTR name , LONG pri , BPTR segList , LONG stackSize ) ;
 void Exit ( LONG returnCode ) ;
 BPTR LoadSeg ( CONST_STRPTR name ) ;
 void UnLoadSeg ( BPTR seglist ) ;
 struct MsgPort * DeviceProc ( CONST_STRPTR name ) ;
 LONG SetComment ( CONST_STRPTR name , CONST_STRPTR comment ) ;
 LONG SetProtection ( CONST_STRPTR name , LONG protect ) ;
 struct DateStamp * DateStamp ( struct DateStamp * date ) ;
 void Delay ( LONG timeout ) ;
 LONG WaitForChar ( BPTR file , LONG timeout ) ;
 BPTR ParentDir ( BPTR lock ) ;
 LONG IsInteractive ( BPTR file ) ;
 LONG Execute ( CONST_STRPTR string , BPTR file , BPTR file2 ) ;


 APTR AllocDosObject ( ULONG type , const struct TagItem * tags ) ;
 APTR AllocDosObjectTagList ( ULONG type , const struct TagItem * tags ) ;
 APTR AllocDosObjectTags ( ULONG type , ULONG tag1type , ... ) ;
 void FreeDosObject ( ULONG type , APTR ptr ) ;

 LONG DoPkt ( struct MsgPort * port , LONG action , LONG arg1 , LONG arg2 , LONG arg3 , LONG arg4 , LONG arg5 ) ;
 LONG DoPkt0 ( struct MsgPort * port , LONG action ) ;
 LONG DoPkt1 ( struct MsgPort * port , LONG action , LONG arg1 ) ;
 LONG DoPkt2 ( struct MsgPort * port , LONG action , LONG arg1 , LONG arg2 ) ;
 LONG DoPkt3 ( struct MsgPort * port , LONG action , LONG arg1 , LONG arg2 , LONG arg3 ) ;
 LONG DoPkt4 ( struct MsgPort * port , LONG action , LONG arg1 , LONG arg2 , LONG arg3 , LONG arg4 ) ;
 void SendPkt ( struct DosPacket * dp , struct MsgPort * port , struct MsgPort * replyport ) ;
 struct DosPacket * WaitPkt ( void ) ;
 void ReplyPkt ( struct DosPacket * dp , LONG res1 , LONG res2 ) ;
 void AbortPkt ( struct MsgPort * port , struct DosPacket * pkt ) ;

 BOOL LockRecord ( BPTR fh , ULONG offset , ULONG length , ULONG mode , ULONG timeout ) ;
 BOOL LockRecords ( const struct RecordLock * recArray , ULONG timeout ) ;
 BOOL UnLockRecord ( BPTR fh , ULONG offset , ULONG length ) ;
 BOOL UnLockRecords ( const struct RecordLock * recArray ) ;

 BPTR SelectInput ( BPTR fh ) ;
 BPTR SelectOutput ( BPTR fh ) ;
 LONG FGetC ( BPTR fh ) ;
 LONG FPutC ( BPTR fh , LONG ch ) ;
 LONG UnGetC ( BPTR fh , LONG character ) ;
 LONG FRead ( BPTR fh , APTR block , ULONG blocklen , ULONG number ) ;
 LONG FWrite ( BPTR fh , CONST_APTR block , ULONG blocklen , ULONG number ) ;
 STRPTR FGets ( BPTR fh , STRPTR buf , ULONG buflen ) ;
 LONG FPuts ( BPTR fh , CONST_STRPTR str ) ;
 void VFWritef ( BPTR fh , CONST_STRPTR format , const LONG * argarray ) ;
 void FWritef ( BPTR fh , CONST_STRPTR format , ... ) ;
 LONG VFPrintf ( BPTR fh , CONST_STRPTR format , CONST_APTR argarray ) ;
 LONG FPrintf ( BPTR fh , CONST_STRPTR format , ... ) ;
 LONG Flush ( BPTR fh ) ;
 LONG SetVBuf ( BPTR fh , STRPTR buff , LONG type , LONG size ) ;

 BPTR DupLockFromFH ( BPTR fh ) ;
 BPTR OpenFromLock ( BPTR lock ) ;
 BPTR ParentOfFH ( BPTR fh ) ;
 BOOL ExamineFH ( BPTR fh , struct FileInfoBlock * fib ) ;
 LONG SetFileDate ( CONST_STRPTR name , const struct DateStamp * date ) ;
 LONG NameFromLock ( BPTR lock , STRPTR buffer , LONG len ) ;
 LONG NameFromFH ( BPTR fh , STRPTR buffer , LONG len ) ;
 WORD SplitName ( CONST_STRPTR name , ULONG separator , STRPTR buf , LONG oldpos , LONG size ) ;
 LONG SameLock ( BPTR lock1 , BPTR lock2 ) ;
 LONG SetMode ( BPTR fh , LONG mode ) ;
 LONG ExAll ( BPTR lock , struct ExAllData * buffer , LONG size , LONG data , struct ExAllControl * control ) ;
 LONG ReadLink ( struct MsgPort * port , BPTR lock , CONST_STRPTR path , STRPTR buffer , ULONG size ) ;
 LONG MakeLink ( CONST_STRPTR name , LONG dest , LONG soft ) ;
 LONG ChangeMode ( LONG type , BPTR fh , LONG newmode ) ;
 LONG SetFileSize ( BPTR fh , LONG pos , LONG mode ) ;

 LONG SetIoErr ( LONG result ) ;
 BOOL Fault ( LONG code , CONST_STRPTR header , STRPTR buffer , LONG len ) ;
 BOOL PrintFault ( LONG code , CONST_STRPTR header ) ;
 LONG ErrorReport ( LONG code , LONG type , ULONG arg1 , struct MsgPort * device ) ;

 struct CommandLineInterface * Cli ( void ) ;
 struct Process * CreateNewProc ( const struct TagItem * tags ) ;
 struct Process * CreateNewProcTagList ( const struct TagItem * tags ) ;
 struct Process * CreateNewProcTags ( ULONG tag1type , ... ) ;
 LONG RunCommand ( BPTR seg , LONG stack , CONST_STRPTR paramptr , LONG paramlen ) ;
 struct MsgPort * GetConsoleTask ( void ) ;
 struct MsgPort * SetConsoleTask ( struct MsgPort * task ) ;
 struct MsgPort * GetFileSysTask ( void ) ;
 struct MsgPort * SetFileSysTask ( struct MsgPort * task ) ;
 STRPTR GetArgStr ( void ) ;
 STRPTR SetArgStr ( STRPTR string ) ;
 struct Process * FindCliProc ( ULONG num ) ;
 ULONG MaxCli ( void ) ;
 BOOL SetCurrentDirName ( CONST_STRPTR name ) ;
 BOOL GetCurrentDirName ( STRPTR buf , LONG len ) ;
 BOOL SetProgramName ( CONST_STRPTR name ) ;
 BOOL GetProgramName ( STRPTR buf , LONG len ) ;
 BOOL SetPrompt ( CONST_STRPTR name ) ;
 BOOL GetPrompt ( STRPTR buf , LONG len ) ;
 BPTR SetProgramDir ( BPTR lock ) ;
 BPTR GetProgramDir ( void ) ;

 LONG SystemTagList ( CONST_STRPTR command , const struct TagItem * tags ) ;
 LONG System ( CONST_STRPTR command , const struct TagItem * tags ) ;
 LONG SystemTags ( CONST_STRPTR command , ULONG tag1type , ... ) ;
 LONG AssignLock ( CONST_STRPTR name , BPTR lock ) ;
 BOOL AssignLate ( CONST_STRPTR name , CONST_STRPTR path ) ;
 BOOL AssignPath ( CONST_STRPTR name , CONST_STRPTR path ) ;
 BOOL AssignAdd ( CONST_STRPTR name , BPTR lock ) ;
 LONG RemAssignList ( CONST_STRPTR name , BPTR lock ) ;
 struct DevProc * GetDeviceProc ( CONST_STRPTR name , struct DevProc * dp ) ;
 void FreeDeviceProc ( struct DevProc * dp ) ;
 struct DosList * LockDosList ( ULONG flags ) ;
 void UnLockDosList ( ULONG flags ) ;
 struct DosList * AttemptLockDosList ( ULONG flags ) ;
 BOOL RemDosEntry ( struct DosList * dlist ) ;
 LONG AddDosEntry ( struct DosList * dlist ) ;
 struct DosList * FindDosEntry ( const struct DosList * dlist , CONST_STRPTR name , ULONG flags ) ;
 struct DosList * NextDosEntry ( const struct DosList * dlist , ULONG flags ) ;
 struct DosList * MakeDosEntry ( CONST_STRPTR name , LONG type ) ;
 void FreeDosEntry ( struct DosList * dlist ) ;
 BOOL IsFileSystem ( CONST_STRPTR name ) ;

 BOOL Format ( CONST_STRPTR filesystem , CONST_STRPTR volumename , ULONG dostype ) ;
 LONG Relabel ( CONST_STRPTR drive , CONST_STRPTR newname ) ;
 LONG Inhibit ( CONST_STRPTR name , LONG onoff ) ;
 LONG AddBuffers ( CONST_STRPTR name , LONG number ) ;

 LONG CompareDates ( const struct DateStamp * date1 , const struct DateStamp * date2 ) ;
 LONG DateToStr ( struct DateTime * datetime ) ;
 LONG StrToDate ( struct DateTime * datetime ) ;

 BPTR InternalLoadSeg ( BPTR fh , BPTR table , const LONG * funcarray , LONG * stack ) ;
 BOOL InternalUnLoadSeg ( BPTR seglist , void ( * freefunc ) ( ) ) ;
 BPTR NewLoadSeg ( CONST_STRPTR file , const struct TagItem * tags ) ;
 BPTR NewLoadSegTagList ( CONST_STRPTR file , const struct TagItem * tags ) ;
 BPTR NewLoadSegTags ( CONST_STRPTR file , ULONG tag1type , ... ) ;
 LONG AddSegment ( CONST_STRPTR name , BPTR seg , LONG system ) ;
 struct Segment * FindSegment ( CONST_STRPTR name , const struct Segment * seg , LONG system ) ;
 LONG RemSegment ( struct Segment * seg ) ;

 LONG CheckSignal ( LONG mask ) ;
 struct RDArgs * ReadArgs ( CONST_STRPTR arg_template , LONG * array , struct RDArgs * args ) ;
 LONG FindArg ( CONST_STRPTR keyword , CONST_STRPTR arg_template ) ;
 LONG ReadItem ( CONST_STRPTR name , LONG maxchars , struct CSource * cSource ) ;
 LONG StrToLong ( CONST_STRPTR string , LONG * value ) ;
 LONG MatchFirst ( CONST_STRPTR pat , struct AnchorPath * anchor ) ;
 LONG MatchNext ( struct AnchorPath * anchor ) ;
 void MatchEnd ( struct AnchorPath * anchor ) ;
 LONG ParsePattern ( CONST_STRPTR pat , UBYTE * patbuf , LONG patbuflen ) ;
 BOOL MatchPattern ( const UBYTE * patbuf , CONST_STRPTR str ) ;
 void FreeArgs ( struct RDArgs * args ) ;
 STRPTR FilePart ( CONST_STRPTR path ) ;
 STRPTR PathPart ( CONST_STRPTR path ) ;
 BOOL AddPart ( STRPTR dirname , CONST_STRPTR filename , ULONG size ) ;

 BOOL StartNotify ( struct NotifyRequest * notify ) ;
 void EndNotify ( struct NotifyRequest * notify ) ;

 BOOL SetVar ( CONST_STRPTR name , CONST_STRPTR buffer , LONG size , LONG flags ) ;
 LONG GetVar ( CONST_STRPTR name , STRPTR buffer , LONG size , LONG flags ) ;
 LONG DeleteVar ( CONST_STRPTR name , ULONG flags ) ;
 struct LocalVar * FindVar ( CONST_STRPTR name , ULONG type ) ;
 LONG CliInitNewcli ( struct DosPacket * dp ) ;
 LONG CliInitRun ( struct DosPacket * dp ) ;
 LONG WriteChars ( CONST_STRPTR buf , ULONG buflen ) ;
 LONG PutStr ( CONST_STRPTR str ) ;
 LONG VPrintf ( CONST_STRPTR format , CONST_APTR argarray ) ;
 LONG Printf ( CONST_STRPTR format , ... ) ;

 LONG ParsePatternNoCase ( CONST_STRPTR pat , UBYTE * patbuf , LONG patbuflen ) ;
 BOOL MatchPatternNoCase ( const UBYTE * patbuf , CONST_STRPTR str ) ;

 BOOL SameDevice ( BPTR lock1 , BPTR lock2 ) ;





 void ExAllEnd ( BPTR lock , struct ExAllData * buffer , LONG size , LONG data , struct ExAllControl * control ) ;
 BOOL SetOwner ( CONST_STRPTR name , LONG owner_info ) ;

 LONG VolumeRequestHook ( CONST_STRPTR vol ) ;
 BPTR GetCurrentDir ( void ) ;
 LONG PutErrStr ( CONST_STRPTR str ) ;
 LONG ErrorOutput ( void ) ;
 LONG SelectError ( BPTR fh ) ;
 APTR DoShellMethodTagList ( ULONG method , const struct TagItem * tags ) ;
 APTR DoShellMethod ( ULONG method , ULONG tag1type , ... ) ;
 LONG ScanStackToken ( BPTR seg , LONG defaultstack ) ;
#line 10 "proto/dos.h"
#pragma stdargs-off



 extern struct DosLibrary * DOSBase ;
#line 8 "inline/dos_protos.h"
 BPTR __Open ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) LONG accessMode ) = "\tjsr\t-30(a6)" ;


 LONG __Close ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR file ) = "\tjsr\t-36(a6)" ;


 LONG __Read ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR file , __reg ( "d2" ) APTR buffer , __reg ( "d3" ) LONG length ) = "\tjsr\t-42(a6)" ;


 LONG __Write ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR file , __reg ( "d2" ) CONST_APTR buffer , __reg ( "d3" ) LONG length ) = "\tjsr\t-48(a6)" ;


 BPTR __Input ( __reg ( "a6" ) void * ) = "\tjsr\t-54(a6)" ;


 BPTR __Output ( __reg ( "a6" ) void * ) = "\tjsr\t-60(a6)" ;


 LONG __Seek ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR file , __reg ( "d2" ) LONG position , __reg ( "d3" ) LONG offset ) = "\tjsr\t-66(a6)" ;


 LONG __DeleteFile ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name ) = "\tjsr\t-72(a6)" ;


 LONG __Rename ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR oldName , __reg ( "d2" ) CONST_STRPTR newName ) = "\tjsr\t-78(a6)" ;


 BPTR __Lock ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) LONG type ) = "\tjsr\t-84(a6)" ;


 void __UnLock ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock ) = "\tjsr\t-90(a6)" ;


 BPTR __DupLock ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock ) = "\tjsr\t-96(a6)" ;


 LONG __Examine ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock , __reg ( "d2" ) struct FileInfoBlock * fileInfoBlock ) = "\tjsr\t-102(a6)" ;


 LONG __ExNext ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock , __reg ( "d2" ) struct FileInfoBlock * fileInfoBlock ) = "\tjsr\t-108(a6)" ;


 LONG __Info ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock , __reg ( "d2" ) struct InfoData * parameterBlock ) = "\tjsr\t-114(a6)" ;


 BPTR __CreateDir ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name ) = "\tjsr\t-120(a6)" ;


 BPTR __CurrentDir ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock ) = "\tjsr\t-126(a6)" ;


 LONG __IoErr ( __reg ( "a6" ) void * ) = "\tjsr\t-132(a6)" ;


 struct MsgPort * __CreateProc ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) LONG pri , __reg ( "d3" ) BPTR segList , __reg ( "d4" ) LONG stackSize ) = "\tjsr\t-138(a6)" ;


 void __Exit ( __reg ( "a6" ) void * , __reg ( "d1" ) LONG returnCode ) = "\tjsr\t-144(a6)" ;


 BPTR __LoadSeg ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name ) = "\tjsr\t-150(a6)" ;


 void __UnLoadSeg ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR seglist ) = "\tjsr\t-156(a6)" ;


 struct MsgPort * __DeviceProc ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name ) = "\tjsr\t-174(a6)" ;


 LONG __SetComment ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) CONST_STRPTR comment ) = "\tjsr\t-180(a6)" ;


 LONG __SetProtection ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) LONG protect ) = "\tjsr\t-186(a6)" ;


 struct DateStamp * __DateStamp ( __reg ( "a6" ) void * , __reg ( "d1" ) struct DateStamp * date ) = "\tjsr\t-192(a6)" ;


 void __Delay ( __reg ( "a6" ) void * , __reg ( "d1" ) LONG timeout ) = "\tjsr\t-198(a6)" ;


 LONG __WaitForChar ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR file , __reg ( "d2" ) LONG timeout ) = "\tjsr\t-204(a6)" ;


 BPTR __ParentDir ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock ) = "\tjsr\t-210(a6)" ;


 LONG __IsInteractive ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR file ) = "\tjsr\t-216(a6)" ;


 LONG __Execute ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR string , __reg ( "d2" ) BPTR file , __reg ( "d3" ) BPTR file2 ) = "\tjsr\t-222(a6)" ;


 APTR __AllocDosObject ( __reg ( "a6" ) void * , __reg ( "d1" ) ULONG type , __reg ( "d2" ) const struct TagItem * tags ) = "\tjsr\t-228(a6)" ;


 APTR __AllocDosObjectTagList ( __reg ( "a6" ) void * , __reg ( "d1" ) ULONG type , __reg ( "d2" ) const struct TagItem * tags ) = "\tjsr\t-228(a6)" ;



 APTR __AllocDosObjectTags ( __reg ( "a6" ) void * , __reg ( "d1" ) ULONG type , ULONG tags , ... ) = "\tmove.l\td2,-(a7)\n\tmove.l\ta7,d2\n\taddq.l\t#4,d2\n\tjsr\t-228(a6)\n\tmove.l\t(a7)+,d2" ;



 void __FreeDosObject ( __reg ( "a6" ) void * , __reg ( "d1" ) ULONG type , __reg ( "d2" ) APTR ptr ) = "\tjsr\t-234(a6)" ;


 LONG __DoPkt ( __reg ( "a6" ) void * , __reg ( "d1" ) struct MsgPort * port , __reg ( "d2" ) LONG action , __reg ( "d3" ) LONG arg1 , __reg ( "d4" ) LONG arg2 , __reg ( "d5" ) LONG arg3 , __reg ( "d6" ) LONG arg4 , __reg ( "d7" ) LONG arg5 ) = "\tjsr\t-240(a6)" ;


 LONG __DoPkt0 ( __reg ( "a6" ) void * , __reg ( "d1" ) struct MsgPort * port , __reg ( "d2" ) LONG action ) = "\tjsr\t-240(a6)" ;


 LONG __DoPkt1 ( __reg ( "a6" ) void * , __reg ( "d1" ) struct MsgPort * port , __reg ( "d2" ) LONG action , __reg ( "d3" ) LONG arg1 ) = "\tjsr\t-240(a6)" ;


 LONG __DoPkt2 ( __reg ( "a6" ) void * , __reg ( "d1" ) struct MsgPort * port , __reg ( "d2" ) LONG action , __reg ( "d3" ) LONG arg1 , __reg ( "d4" ) LONG arg2 ) = "\tjsr\t-240(a6)" ;


 LONG __DoPkt3 ( __reg ( "a6" ) void * , __reg ( "d1" ) struct MsgPort * port , __reg ( "d2" ) LONG action , __reg ( "d3" ) LONG arg1 , __reg ( "d4" ) LONG arg2 , __reg ( "d5" ) LONG arg3 ) = "\tjsr\t-240(a6)" ;


 LONG __DoPkt4 ( __reg ( "a6" ) void * , __reg ( "d1" ) struct MsgPort * port , __reg ( "d2" ) LONG action , __reg ( "d3" ) LONG arg1 , __reg ( "d4" ) LONG arg2 , __reg ( "d5" ) LONG arg3 , __reg ( "d6" ) LONG arg4 ) = "\tjsr\t-240(a6)" ;


 void __SendPkt ( __reg ( "a6" ) void * , __reg ( "d1" ) struct DosPacket * dp , __reg ( "d2" ) struct MsgPort * port , __reg ( "d3" ) struct MsgPort * replyport ) = "\tjsr\t-246(a6)" ;


 struct DosPacket * __WaitPkt ( __reg ( "a6" ) void * ) = "\tjsr\t-252(a6)" ;


 void __ReplyPkt ( __reg ( "a6" ) void * , __reg ( "d1" ) struct DosPacket * dp , __reg ( "d2" ) LONG res1 , __reg ( "d3" ) LONG res2 ) = "\tjsr\t-258(a6)" ;


 void __AbortPkt ( __reg ( "a6" ) void * , __reg ( "d1" ) struct MsgPort * port , __reg ( "d2" ) struct DosPacket * pkt ) = "\tjsr\t-264(a6)" ;


 BOOL __LockRecord ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) ULONG offset , __reg ( "d3" ) ULONG length , __reg ( "d4" ) ULONG mode , __reg ( "d5" ) ULONG timeout ) = "\tjsr\t-270(a6)" ;


 BOOL __LockRecords ( __reg ( "a6" ) void * , __reg ( "d1" ) const struct RecordLock * recArray , __reg ( "d2" ) ULONG timeout ) = "\tjsr\t-276(a6)" ;


 BOOL __UnLockRecord ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) ULONG offset , __reg ( "d3" ) ULONG length ) = "\tjsr\t-282(a6)" ;


 BOOL __UnLockRecords ( __reg ( "a6" ) void * , __reg ( "d1" ) const struct RecordLock * recArray ) = "\tjsr\t-288(a6)" ;


 BPTR __SelectInput ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh ) = "\tjsr\t-294(a6)" ;


 BPTR __SelectOutput ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh ) = "\tjsr\t-300(a6)" ;


 LONG __FGetC ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh ) = "\tjsr\t-306(a6)" ;


 LONG __FPutC ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) LONG ch ) = "\tjsr\t-312(a6)" ;


 LONG __UnGetC ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) LONG character ) = "\tjsr\t-318(a6)" ;


 LONG __FRead ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) APTR block , __reg ( "d3" ) ULONG blocklen , __reg ( "d4" ) ULONG number ) = "\tjsr\t-324(a6)" ;


 LONG __FWrite ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) CONST_APTR block , __reg ( "d3" ) ULONG blocklen , __reg ( "d4" ) ULONG number ) = "\tjsr\t-330(a6)" ;


 STRPTR __FGets ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) STRPTR buf , __reg ( "d3" ) ULONG buflen ) = "\tjsr\t-336(a6)" ;


 LONG __FPuts ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) CONST_STRPTR str ) = "\tjsr\t-342(a6)" ;


 void __VFWritef ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) CONST_STRPTR format , __reg ( "d3" ) const LONG * argarray ) = "\tjsr\t-348(a6)" ;



 void __FWritef ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) CONST_STRPTR format , ... ) = "\tmove.l\td3,-(a7)\n\tmove.l\ta7,d3\n\taddq.l\t#4,d3\n\tjsr\t-348(a6)\n\tmove.l\t(a7)+,d3" ;



 LONG __VFPrintf ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) CONST_STRPTR format , __reg ( "d3" ) CONST_APTR argarray ) = "\tjsr\t-354(a6)" ;



 LONG __FPrintf ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) CONST_STRPTR format , ... ) = "\tmove.l\td3,-(a7)\n\tmove.l\ta7,d3\n\taddq.l\t#4,d3\n\tjsr\t-354(a6)\n\tmove.l\t(a7)+,d3" ;



 LONG __Flush ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh ) = "\tjsr\t-360(a6)" ;


 LONG __SetVBuf ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) STRPTR buff , __reg ( "d3" ) LONG type , __reg ( "d4" ) LONG size ) = "\tjsr\t-366(a6)" ;


 BPTR __DupLockFromFH ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh ) = "\tjsr\t-372(a6)" ;


 BPTR __OpenFromLock ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock ) = "\tjsr\t-378(a6)" ;


 BPTR __ParentOfFH ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh ) = "\tjsr\t-384(a6)" ;


 BOOL __ExamineFH ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) struct FileInfoBlock * fib ) = "\tjsr\t-390(a6)" ;


 LONG __SetFileDate ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) const struct DateStamp * date ) = "\tjsr\t-396(a6)" ;


 LONG __NameFromLock ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock , __reg ( "d2" ) STRPTR buffer , __reg ( "d3" ) LONG len ) = "\tjsr\t-402(a6)" ;


 LONG __NameFromFH ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) STRPTR buffer , __reg ( "d3" ) LONG len ) = "\tjsr\t-408(a6)" ;


 WORD __SplitName ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) ULONG separator , __reg ( "d3" ) STRPTR buf , __reg ( "d4" ) LONG oldpos , __reg ( "d5" ) LONG size ) = "\tjsr\t-414(a6)" ;


 LONG __SameLock ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock1 , __reg ( "d2" ) BPTR lock2 ) = "\tjsr\t-420(a6)" ;


 LONG __SetMode ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) LONG mode ) = "\tjsr\t-426(a6)" ;


 LONG __ExAll ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock , __reg ( "d2" ) struct ExAllData * buffer , __reg ( "d3" ) LONG size , __reg ( "d4" ) LONG data , __reg ( "d5" ) struct ExAllControl * control ) = "\tjsr\t-432(a6)" ;


 LONG __ReadLink ( __reg ( "a6" ) void * , __reg ( "d1" ) struct MsgPort * port , __reg ( "d2" ) BPTR lock , __reg ( "d3" ) CONST_STRPTR path , __reg ( "d4" ) STRPTR buffer , __reg ( "d5" ) ULONG size ) = "\tjsr\t-438(a6)" ;


 LONG __MakeLink ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) LONG dest , __reg ( "d3" ) LONG soft ) = "\tjsr\t-444(a6)" ;


 LONG __ChangeMode ( __reg ( "a6" ) void * , __reg ( "d1" ) LONG type , __reg ( "d2" ) BPTR fh , __reg ( "d3" ) LONG newmode ) = "\tjsr\t-450(a6)" ;


 LONG __SetFileSize ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh , __reg ( "d2" ) LONG pos , __reg ( "d3" ) LONG mode ) = "\tjsr\t-456(a6)" ;


 LONG __SetIoErr ( __reg ( "a6" ) void * , __reg ( "d1" ) LONG result ) = "\tjsr\t-462(a6)" ;


 BOOL __Fault ( __reg ( "a6" ) void * , __reg ( "d1" ) LONG code , __reg ( "d2" ) CONST_STRPTR header , __reg ( "d3" ) STRPTR buffer , __reg ( "d4" ) LONG len ) = "\tjsr\t-468(a6)" ;


 BOOL __PrintFault ( __reg ( "a6" ) void * , __reg ( "d1" ) LONG code , __reg ( "d2" ) CONST_STRPTR header ) = "\tjsr\t-474(a6)" ;


 LONG __ErrorReport ( __reg ( "a6" ) void * , __reg ( "d1" ) LONG code , __reg ( "d2" ) LONG type , __reg ( "d3" ) ULONG arg1 , __reg ( "d4" ) struct MsgPort * device ) = "\tjsr\t-480(a6)" ;


 struct CommandLineInterface * __Cli ( __reg ( "a6" ) void * ) = "\tjsr\t-492(a6)" ;


 struct Process * __CreateNewProc ( __reg ( "a6" ) void * , __reg ( "d1" ) const struct TagItem * tags ) = "\tjsr\t-498(a6)" ;


 struct Process * __CreateNewProcTagList ( __reg ( "a6" ) void * , __reg ( "d1" ) const struct TagItem * tags ) = "\tjsr\t-498(a6)" ;



 struct Process * __CreateNewProcTags ( __reg ( "a6" ) void * , ULONG tags , ... ) = "\tmove.l\td1,-(a7)\n\tmove.l\ta7,d1\n\taddq.l\t#4,d1\n\tjsr\t-498(a6)\n\tmove.l\t(a7)+,d1" ;



 LONG __RunCommand ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR seg , __reg ( "d2" ) LONG stack , __reg ( "d3" ) CONST_STRPTR paramptr , __reg ( "d4" ) LONG paramlen ) = "\tjsr\t-504(a6)" ;


 struct MsgPort * __GetConsoleTask ( __reg ( "a6" ) void * ) = "\tjsr\t-510(a6)" ;


 struct MsgPort * __SetConsoleTask ( __reg ( "a6" ) void * , __reg ( "d1" ) struct MsgPort * task ) = "\tjsr\t-516(a6)" ;


 struct MsgPort * __GetFileSysTask ( __reg ( "a6" ) void * ) = "\tjsr\t-522(a6)" ;


 struct MsgPort * __SetFileSysTask ( __reg ( "a6" ) void * , __reg ( "d1" ) struct MsgPort * task ) = "\tjsr\t-528(a6)" ;


 STRPTR __GetArgStr ( __reg ( "a6" ) void * ) = "\tjsr\t-534(a6)" ;


 STRPTR __SetArgStr ( __reg ( "a6" ) void * , __reg ( "d1" ) STRPTR string ) = "\tjsr\t-540(a6)" ;


 struct Process * __FindCliProc ( __reg ( "a6" ) void * , __reg ( "d1" ) ULONG num ) = "\tjsr\t-546(a6)" ;


 ULONG __MaxCli ( __reg ( "a6" ) void * ) = "\tjsr\t-552(a6)" ;


 BOOL __SetCurrentDirName ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name ) = "\tjsr\t-558(a6)" ;


 BOOL __GetCurrentDirName ( __reg ( "a6" ) void * , __reg ( "d1" ) STRPTR buf , __reg ( "d2" ) LONG len ) = "\tjsr\t-564(a6)" ;


 BOOL __SetProgramName ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name ) = "\tjsr\t-570(a6)" ;


 BOOL __GetProgramName ( __reg ( "a6" ) void * , __reg ( "d1" ) STRPTR buf , __reg ( "d2" ) LONG len ) = "\tjsr\t-576(a6)" ;


 BOOL __SetPrompt ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name ) = "\tjsr\t-582(a6)" ;


 BOOL __GetPrompt ( __reg ( "a6" ) void * , __reg ( "d1" ) STRPTR buf , __reg ( "d2" ) LONG len ) = "\tjsr\t-588(a6)" ;


 BPTR __SetProgramDir ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock ) = "\tjsr\t-594(a6)" ;


 BPTR __GetProgramDir ( __reg ( "a6" ) void * ) = "\tjsr\t-600(a6)" ;


 LONG __SystemTagList ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR command , __reg ( "d2" ) const struct TagItem * tags ) = "\tjsr\t-606(a6)" ;


 LONG __System ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR command , __reg ( "d2" ) const struct TagItem * tags ) = "\tjsr\t-606(a6)" ;



 LONG __SystemTags ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR command , ULONG tags , ... ) = "\tmove.l\td2,-(a7)\n\tmove.l\ta7,d2\n\taddq.l\t#4,d2\n\tjsr\t-606(a6)\n\tmove.l\t(a7)+,d2" ;



 LONG __AssignLock ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) BPTR lock ) = "\tjsr\t-612(a6)" ;


 BOOL __AssignLate ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) CONST_STRPTR path ) = "\tjsr\t-618(a6)" ;


 BOOL __AssignPath ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) CONST_STRPTR path ) = "\tjsr\t-624(a6)" ;


 BOOL __AssignAdd ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) BPTR lock ) = "\tjsr\t-630(a6)" ;


 LONG __RemAssignList ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) BPTR lock ) = "\tjsr\t-636(a6)" ;


 struct DevProc * __GetDeviceProc ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) struct DevProc * dp ) = "\tjsr\t-642(a6)" ;


 void __FreeDeviceProc ( __reg ( "a6" ) void * , __reg ( "d1" ) struct DevProc * dp ) = "\tjsr\t-648(a6)" ;


 struct DosList * __LockDosList ( __reg ( "a6" ) void * , __reg ( "d1" ) ULONG flags ) = "\tjsr\t-654(a6)" ;


 void __UnLockDosList ( __reg ( "a6" ) void * , __reg ( "d1" ) ULONG flags ) = "\tjsr\t-660(a6)" ;


 struct DosList * __AttemptLockDosList ( __reg ( "a6" ) void * , __reg ( "d1" ) ULONG flags ) = "\tjsr\t-666(a6)" ;


 BOOL __RemDosEntry ( __reg ( "a6" ) void * , __reg ( "d1" ) struct DosList * dlist ) = "\tjsr\t-672(a6)" ;


 LONG __AddDosEntry ( __reg ( "a6" ) void * , __reg ( "d1" ) struct DosList * dlist ) = "\tjsr\t-678(a6)" ;


 struct DosList * __FindDosEntry ( __reg ( "a6" ) void * , __reg ( "d1" ) const struct DosList * dlist , __reg ( "d2" ) CONST_STRPTR name , __reg ( "d3" ) ULONG flags ) = "\tjsr\t-684(a6)" ;


 struct DosList * __NextDosEntry ( __reg ( "a6" ) void * , __reg ( "d1" ) const struct DosList * dlist , __reg ( "d2" ) ULONG flags ) = "\tjsr\t-690(a6)" ;


 struct DosList * __MakeDosEntry ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) LONG type ) = "\tjsr\t-696(a6)" ;


 void __FreeDosEntry ( __reg ( "a6" ) void * , __reg ( "d1" ) struct DosList * dlist ) = "\tjsr\t-702(a6)" ;


 BOOL __IsFileSystem ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name ) = "\tjsr\t-708(a6)" ;


 BOOL __Format ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR filesystem , __reg ( "d2" ) CONST_STRPTR volumename , __reg ( "d3" ) ULONG dostype ) = "\tjsr\t-714(a6)" ;


 LONG __Relabel ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR drive , __reg ( "d2" ) CONST_STRPTR newname ) = "\tjsr\t-720(a6)" ;


 LONG __Inhibit ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) LONG onoff ) = "\tjsr\t-726(a6)" ;


 LONG __AddBuffers ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) LONG number ) = "\tjsr\t-732(a6)" ;


 LONG __CompareDates ( __reg ( "a6" ) void * , __reg ( "d1" ) const struct DateStamp * date1 , __reg ( "d2" ) const struct DateStamp * date2 ) = "\tjsr\t-738(a6)" ;


 LONG __DateToStr ( __reg ( "a6" ) void * , __reg ( "d1" ) struct DateTime * datetime ) = "\tjsr\t-744(a6)" ;


 LONG __StrToDate ( __reg ( "a6" ) void * , __reg ( "d1" ) struct DateTime * datetime ) = "\tjsr\t-750(a6)" ;


 BPTR __InternalLoadSeg ( __reg ( "a6" ) void * , __reg ( "d0" ) BPTR fh , __reg ( "a0" ) void * table , __reg ( "a1" ) const LONG * funcarray , __reg ( "a2" ) LONG * stack ) = "\tjsr\t-756(a6)" ;


 BOOL __InternalUnLoadSeg ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR seglist , __reg ( "a1" ) void ( * freefunc ) ( ) ) = "\tjsr\t-762(a6)" ;


 BPTR __NewLoadSeg ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR file , __reg ( "d2" ) const struct TagItem * tags ) = "\tjsr\t-768(a6)" ;


 BPTR __NewLoadSegTagList ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR file , __reg ( "d2" ) const struct TagItem * tags ) = "\tjsr\t-768(a6)" ;



 BPTR __NewLoadSegTags ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR file , ULONG tags , ... ) = "\tmove.l\td2,-(a7)\n\tmove.l\ta7,d2\n\taddq.l\t#4,d2\n\tjsr\t-768(a6)\n\tmove.l\t(a7)+,d2" ;



 LONG __AddSegment ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) BPTR seg , __reg ( "d3" ) LONG system ) = "\tjsr\t-774(a6)" ;


 struct Segment * __FindSegment ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) const struct Segment * seg , __reg ( "d3" ) LONG system ) = "\tjsr\t-780(a6)" ;


 LONG __RemSegment ( __reg ( "a6" ) void * , __reg ( "d1" ) struct Segment * seg ) = "\tjsr\t-786(a6)" ;


 LONG __CheckSignal ( __reg ( "a6" ) void * , __reg ( "d1" ) LONG mask ) = "\tjsr\t-792(a6)" ;


 struct RDArgs * __ReadArgs ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR arg_template , __reg ( "d2" ) LONG * array , __reg ( "d3" ) struct RDArgs * args ) = "\tjsr\t-798(a6)" ;


 LONG __FindArg ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR keyword , __reg ( "d2" ) CONST_STRPTR arg_template ) = "\tjsr\t-804(a6)" ;


 LONG __ReadItem ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) LONG maxchars , __reg ( "d3" ) struct CSource * cSource ) = "\tjsr\t-810(a6)" ;


 LONG __StrToLong ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR string , __reg ( "d2" ) LONG * value ) = "\tjsr\t-816(a6)" ;


 LONG __MatchFirst ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR pat , __reg ( "d2" ) struct AnchorPath * anchor ) = "\tjsr\t-822(a6)" ;


 LONG __MatchNext ( __reg ( "a6" ) void * , __reg ( "d1" ) struct AnchorPath * anchor ) = "\tjsr\t-828(a6)" ;


 void __MatchEnd ( __reg ( "a6" ) void * , __reg ( "d1" ) struct AnchorPath * anchor ) = "\tjsr\t-834(a6)" ;


 LONG __ParsePattern ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR pat , __reg ( "d2" ) UBYTE * patbuf , __reg ( "d3" ) LONG patbuflen ) = "\tjsr\t-840(a6)" ;


 BOOL __MatchPattern ( __reg ( "a6" ) void * , __reg ( "d1" ) const UBYTE * patbuf , __reg ( "d2" ) CONST_STRPTR str ) = "\tjsr\t-846(a6)" ;


 void __FreeArgs ( __reg ( "a6" ) void * , __reg ( "d1" ) struct RDArgs * args ) = "\tjsr\t-858(a6)" ;


 STRPTR __FilePart ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR path ) = "\tjsr\t-870(a6)" ;


 STRPTR __PathPart ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR path ) = "\tjsr\t-876(a6)" ;


 BOOL __AddPart ( __reg ( "a6" ) void * , __reg ( "d1" ) STRPTR dirname , __reg ( "d2" ) CONST_STRPTR filename , __reg ( "d3" ) ULONG size ) = "\tjsr\t-882(a6)" ;


 BOOL __StartNotify ( __reg ( "a6" ) void * , __reg ( "d1" ) struct NotifyRequest * notify ) = "\tjsr\t-888(a6)" ;


 void __EndNotify ( __reg ( "a6" ) void * , __reg ( "d1" ) struct NotifyRequest * notify ) = "\tjsr\t-894(a6)" ;


 BOOL __SetVar ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) CONST_STRPTR buffer , __reg ( "d3" ) LONG size , __reg ( "d4" ) LONG flags ) = "\tjsr\t-900(a6)" ;


 LONG __GetVar ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) STRPTR buffer , __reg ( "d3" ) LONG size , __reg ( "d4" ) LONG flags ) = "\tjsr\t-906(a6)" ;


 LONG __DeleteVar ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) ULONG flags ) = "\tjsr\t-912(a6)" ;


 struct LocalVar * __FindVar ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) ULONG type ) = "\tjsr\t-918(a6)" ;


 LONG __CliInitNewcli ( __reg ( "a6" ) void * , __reg ( "a0" ) struct DosPacket * dp ) = "\tjsr\t-930(a6)" ;


 LONG __CliInitRun ( __reg ( "a6" ) void * , __reg ( "a0" ) struct DosPacket * dp ) = "\tjsr\t-936(a6)" ;


 LONG __WriteChars ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR buf , __reg ( "d2" ) ULONG buflen ) = "\tjsr\t-942(a6)" ;


 LONG __PutStr ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR str ) = "\tjsr\t-948(a6)" ;


 LONG __VPrintf ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR format , __reg ( "d2" ) CONST_APTR argarray ) = "\tjsr\t-954(a6)" ;



 LONG __Printf ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR format , ... ) = "\tmove.l\td2,-(a7)\n\tmove.l\ta7,d2\n\taddq.l\t#4,d2\n\tjsr\t-954(a6)\n\tmove.l\t(a7)+,d2" ;



 LONG __ParsePatternNoCase ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR pat , __reg ( "d2" ) UBYTE * patbuf , __reg ( "d3" ) LONG patbuflen ) = "\tjsr\t-966(a6)" ;


 BOOL __MatchPatternNoCase ( __reg ( "a6" ) void * , __reg ( "d1" ) const UBYTE * patbuf , __reg ( "d2" ) CONST_STRPTR str ) = "\tjsr\t-972(a6)" ;


 BOOL __SameDevice ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock1 , __reg ( "d2" ) BPTR lock2 ) = "\tjsr\t-984(a6)" ;


 void __ExAllEnd ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR lock , __reg ( "d2" ) struct ExAllData * buffer , __reg ( "d3" ) LONG size , __reg ( "d4" ) LONG data , __reg ( "d5" ) struct ExAllControl * control ) = "\tjsr\t-990(a6)" ;


 BOOL __SetOwner ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR name , __reg ( "d2" ) LONG owner_info ) = "\tjsr\t-996(a6)" ;


 LONG __VolumeRequestHook ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR vol ) = "\tjsr\t-1014(a6)" ;


 BPTR __GetCurrentDir ( __reg ( "a6" ) void * ) = "\tjsr\t-1026(a6)" ;


 LONG __PutErrStr ( __reg ( "a6" ) void * , __reg ( "d1" ) CONST_STRPTR str ) = "\tjsr\t-1128(a6)" ;


 LONG __ErrorOutput ( __reg ( "a6" ) void * ) = "\tjsr\t-1134(a6)" ;


 LONG __SelectError ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR fh ) = "\tjsr\t-1140(a6)" ;


 APTR __DoShellMethodTagList ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG method , __reg ( "a0" ) const struct TagItem * tags ) = "\tjsr\t-1152(a6)" ;



 APTR __DoShellMethod ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG method , ULONG tags , ... ) = "\tmove.l\ta0,-(a7)\n\tlea\t4(a7),a0\n\tjsr\t-1152(a6)\n\tmovea.l\t(a7)+,a0" ;



 LONG __ScanStackToken ( __reg ( "a6" ) void * , __reg ( "d1" ) BPTR seg , __reg ( "d2" ) LONG defaultstack ) = "\tjsr\t-1158(a6)" ;
#line 31 "sys/netinclude_types.h"
 typedef long __LONG ;
 typedef unsigned long __ULONG ;
 typedef short __WORD ;
 typedef unsigned short __UWORD ;
 typedef signed char __BYTE ;
 typedef unsigned char __UBYTE ;



 typedef void * __APTR ;






 typedef unsigned char * __STRPTR ;





 typedef unsigned char __TEXT ;
#line 6 "string.h"
 typedef unsigned long size_t ;





 void * memcpy ( void * , const void * , size_t ) ;
 void * memmove ( void * , const void * , size_t ) ;
 char * strcpy ( char * , const char * ) ;
 char * strncpy ( char * , const char * , size_t ) ;
 char * strcat ( char * , const char * ) ;
 char * strncat ( char * , const char * , size_t ) ;
 int memcmp ( const void * , const void * , size_t ) ;
 int strcmp ( const char * , const char * ) ;
 int strncmp ( const char * , const char * , size_t ) ;
 void * memchr ( const void * , int , size_t ) ;
 char * strchr ( const char * , int ) ;
 size_t strcspn ( const char * , const char * ) ;
 char * strpbrk ( const char * , const char * ) ;
 char * strrchr ( const char * , int ) ;
 size_t strspn ( const char * , const char * ) ;
 char * strstr ( const char * , const char * ) ;
 void * memset ( void * , int , size_t ) ;
 size_t strlen ( const char * ) ;
 char * strtok ( char * , const char * ) ;
 char * strerror ( int ) ;
 int strcoll ( const char * , const char * ) ;
 size_t strxfrm ( char * , const char * , size_t ) ;






















































































































 void * __asm_memcpy ( __reg ( "a0" ) void * , __reg ( "a1" ) const void * ,
 __reg ( "d2" ) size_t ) =
 "\tinline\n"
 "\tmove.l\ta0,d0\n"
 "\tsubq.l\t#4,d2\n"
 "\tbcs\t.l3\n"
 "\tmove.l\td0,d1\n"
 "\tlsr.l\t#1,d1\n"
 "\tbcc\t.l1\n"
 "\tmove.b\t(a1)+,(a0)+\n"
 "\tsubq.l\t#1,d2\n"
 "\tbcs\t.l3\n"
 "\taddq.l\t#1,d1\n"
 ".l1\n"
 "\tlsr.l\t#1,d1\n"
 "\tbcc\t.l2\n"
 "\tmove.w\t(a1)+,(a0)+\n"
 "\tsubq.l\t#2,d2\n"
 "\tbcs\t.l3\n"
 ".l2\n"
 "\tmove.l\t(a1)+,(a0)+\n"
 "\tsubq.l\t#4,d2\n"
 "\tbcc\t.l2\n"
 ".l3\n"
 "\taddq.l\t#3,d2\n"
 "\tbcc\t.l5\n"
 ".l4\n"
 "\tmove.b\t(a1)+,(a0)+\n"
 "\tdbf\td2,.l4\n"
 ".l5\n"
 "\teinline" ;
 void * __asm_memcpy_desc ( __reg ( "a0" ) void * , __reg ( "a1" ) const void * ,
 __reg ( "d2" ) size_t ) =
 "\tinline\n"
 "\tsubq.l\t#4,d2\n"
 "\tbcs\t.l3\n"
 "\tmove.l\ta0,d0\n"
 "\tlsr.l\t#1,d0\n"
 "\tbcc\t.l1\n"
 "\tmove.b\t-(a1),-(a0)\n"
 "\tsubq.l\t#1,d2\n"
 "\tbcs\t.l3\n"
 ".l1\n"
 "\tlsr.l\t#1,d0\n"
 "\tbcc\t.l2\n"
 "\tmove.w\t-(a1),-(a0)\n"
 "\tsubq.l\t#2,d2\n"
 "\tbcs\t.l3\n"
 ".l2\n"
 "\tmove.l\t-(a1),-(a0)\n"
 "\tsubq.l\t#4,d2\n"
 "\tbcc\t.l2\n"
 ".l3\n"
 "\taddq.l\t#3,d2\n"
 "\tbcc\t.l5\n"
 ".l4\n"
 "\tmove.b\t-(a1),-(a0)\n"
 "\tdbf\td2,.l4\n"
 ".l5\n"
 "\tmove.l\ta0,d0\n"
 "\teinline" ;
 void * __asm_memset ( __reg ( "a0" ) void * , __reg ( "d0" ) int , __reg ( "d2" ) size_t ) =
 "\tinline\n"
 "\tmove.l\ta0,a1\n"
 "\tsubq.l\t#8,d2\n"
 "\tbcs\t.l3\n"
 "\tmove.l\td0,d1\n"
 "\tlsl.l\t#8,d0\n"
 "\tmove.b\td1,d0\n"
 "\taddq.l\t#4,d2\n"
 "\tmove.l\td0,d1\n"
 "\tswap\td0\n"
 "\tmove.w\td1,d0\n"
 "\tmove.l\ta1,d1\n"
 "\tlsr.l\t#1,d1\n"
 "\tbcc\t.l1\n"
 "\tmove.b\td0,(a0)+\n"
 "\taddq.l\t#1,d1\n"
 "\tsubq.l\t#1,d2\n"
 ".l1\n"
 "\tlsr.l\t#1,d1\n"
 "\tbcc\t.l2\n"
 "\tmove.w\td0,(a0)+\n"
 "\tsubq.l\t#2,d2\n"
 ".l2\n"
 "\tmove.l\td0,(a0)+\n"
 "\tsubq.l\t#4,d2\n"
 "\tbcc\t.l2\n"
 "\taddq.l\t#3,d2\n"
 "\tbcs\t.l4\n"
 "\tbra\t.l5\n"
 ".l3\n"
 "\taddq.l\t#7,d2\n"
 "\tbcc\t.l5\n"
 ".l4\n"
 "\tmove.b\td0,(a0)+\n"
 "\tdbf\td2,.l4\n"
 ".l5\n"
 "\tmove.l\ta1,d0\n"
 "\teinline" ;



 __vattr ( "regused(" "d0/a0" ")" ) size_t __asm_strlen ( __reg ( "a0" ) const char * ) =
 "\tinline\n"
 "\tmove.l\ta0,d0\n"
 ".l1\n"
 "\ttst.b\t(a0)+\n"
 "\tbne\t.l1\n"
 "\tsub.l\ta0,d0\n"
 "\tnot.l\td0\n"
 "\teinline" ;
 __vattr ( "regused(" "d0/a0/a1" ")" ) char * __asm_strcpy ( __reg ( "a0" ) char * , __reg ( "a1" ) const char * ) =
 "\tinline\n"
 "\tmove.l\ta0,d0\n"
 ".l1\n"
 "\tmove.b\t(a1)+,(a0)+\n"
 "\tbne\t.l1\n"
 "\teinline" ;
 char * __asm_strncpy ( __reg ( "a0" ) char * , __reg ( "a1" ) const char * ,
 __reg ( "d1" ) size_t ) =
 "\tinline\n"
 "\tmove.l\ta0,d0\n"
 "\tbra\t.l2\n"
 ".l1\n"
 "\tmove.b\t(a1),(a0)+\n"
 "\tbeq\t.l2\n"
 "\taddq.l\t#1,a1\n"
 ".l2\n"
 "\tsubq.l\t#1,d1\n"
 "\tbpl\t.l1\n"
 "\teinline" ;
 int __asm_strcmp ( __reg ( "a0" ) const char * , __reg ( "a1" ) const char * ) =
 "\tinline\n"
 "\tmoveq\t#0,d0\n"
 "\tmoveq\t#0,d1\n"
 ".l1\n"
 "\tmove.b\t(a0)+,d0\n"
 "\tmove.b\t(a1)+,d1\n"
 "\tbeq\t.l2\n"
 "\tsub.l\td1,d0\n"
 "\tbeq\t.l1\n"
 "\tmoveq\t#0,d1\n"
 ".l2\n"
 "\tsub.l\td1,d0\n"
 "\teinline" ;
 int __asm_strncmp ( __reg ( "a0" ) const char * , __reg ( "a1" ) const char * ,
 __reg ( "d2" ) size_t ) =
 "\tinline\n"
 "\tmoveq\t#0,d0\n"
 "\tmoveq\t#0,d1\n"
 ".l1\n"
 "\tsubq.l\t#1,d2\n"
 "\tbmi\t.l3\n"
 "\tmove.b\t(a0)+,d0\n"
 "\tmove.b\t(a1)+,d1\n"
 "\tbeq\t.l2\n"
 "\tsub.l\td1,d0\n"
 "\tbeq\t.l1\n"
 "\tmoveq\t#0,d1\n"
 ".l2\n"
 "\tsub.l\td1,d0\n"
 ".l3\n"
 "\teinline" ;
 __vattr ( "regused(" "d0/a0/a1" ")" ) char * __asm_strcat ( __reg ( "a0" ) char * , __reg ( "a1" ) const char * ) =
 "\tinline\n"
 "\tmove.l\ta0,d0\n"
 ".l1\n"
 "\ttst.b\t(a0)+\n"
 "\tbne\t.l1\n"
 "\tsubq.l\t#1,a0\n"
 ".l2\n"
 "\tmove.b\t(a1)+,(a0)+\n"
 "\tbne\t.l2\n"
 "\teinline" ;
 char * __asm_strncat ( __reg ( "a0" ) char * , __reg ( "a1" ) const char * ,
 __reg ( "d1" ) size_t ) =
 "\tinline\n"
 "\tmove.l\ta0,d0\n"
 "\ttst.l\td1\n"
 "\tbeq\t.l3\n"
 ".l1\n"
 "\ttst.b\t(a0)+\n"
 "\tbne\t.l1\n"
 "\tsubq.l\t#1,a0\n"
 ".l2\n"
 "\tmove.b\t(a1)+,(a0)+\n"
 "\tbeq\t.l3\n"
 "\tsubq.l\t#1,d1\n"
 "\tbne\t.l2\n"
 "\tclr.b\t(a0)\n"
 ".l3\n"
 "\teinline" ;
 __vattr ( "regused(" "d0/d1/a0" ")" ) char * __asm_strrchr ( __reg ( "a0" ) const char * , __reg ( "d1" ) int ) =
 "\tinline\n"
 "\tmoveq\t#0,d0\n"
 ".l1\n"
 "\tcmp.b\t(a0),d1\n"
 "\tbne\t.l2\n"
 "\tmove.l\ta0,d0\n"
 ".l2\n"
 "\ttst.b\t(a0)+\n"
 "\tbne\t.l1\n"
 "\teinline" ;
#line 11 "stdlib.h"
 typedef char wchar_t ;













 void exit ( int ) ;

 void _Exit ( int ) ;

 void * malloc ( size_t ) ;
 void * calloc ( size_t , size_t ) ;
 void * realloc ( void * , size_t ) ;
 void free ( void * ) ;
 int system ( const char * ) ;
 int rand ( void ) ;
 void srand ( unsigned int ) ;
 double atof ( const char * ) ;
 int atoi ( const char * ) ;
 long atol ( const char * ) ;

 long long atoll ( const char * ) ;

 double strtod ( const char * , char * * ) ;
 long strtol ( const char * , char * * , int ) ;

 signed long long strtoll ( const char * , char * * , int ) ;

 unsigned long strtoul ( const char * , char * * , int ) ;

 unsigned long long strtoull ( const char * , char * * , int ) ;

 void abort ( void ) ;
 int atexit ( void ( * ) ( void ) ) ;
 char * getenv ( const char * ) ;
 void * bsearch ( const void * , const void * , size_t , size_t , int ( * ) ( const void * , const void * ) ) ;
 void qsort ( void * , size_t , size_t , int ( * ) ( const void * , const void * ) ) ;

 typedef struct {
 int quot , rem ;
 } div_t ;

 typedef struct {
 long quot , rem ;
 } ldiv_t ;


 typedef struct {
 long long quot , rem ;
 } lldiv_t ;


 div_t div ( int , int ) ;
 ldiv_t ldiv ( long , long ) ;

 lldiv_t lldiv ( long long , long long ) ;


 int abs ( int ) ;
 long labs ( long ) ;

 long long llabs ( long long ) ;



 __vattr ( "regused(" "d0" ")" ) int __asm_abs ( __reg ( "d0" ) int ) =
 "\tinline\n"
 "\ttst.l\td0\n"
 "\tbpl\t.skip\n"
 "\tneg.l\td0\n"
 ".skip\n"
 "\teinline" ;
 __vattr ( "regused(" "d0" ")" ) long __asm_labs ( __reg ( "d0" ) long ) =
 "\tinline\n"
 "\ttst.l\td0\n"
 "\tbpl\t.skip\n"
 "\tneg.l\td0\n"
 ".skip\n"
 "\teinline" ;



 __vattr ( "regused(" "d0/d1" ")" ) long long __asm_llabs ( __reg ( "d0/d1" ) long long ) =
 "\tinline\n"
 "\ttst.l\td0\n"
 "\tbpl\t.skip\n"
 "\tneg.l\td1\n"
 "\tnegx.l\td0\n"
 ".skip\n"
 "\teinline" ;




 __vattr ( "regused(" "d0/d1" ")" ) div_t __asm_div ( __reg ( "d0" ) int , __reg ( "d1" ) int ) =
 "\tinline\n"
 "\tdivsl.l\td1,d1:d0\n"
 "\teinline" ;
 __vattr ( "regused(" "d0/d1" ")" ) ldiv_t __asm_ldiv ( __reg ( "d0" ) long , __reg ( "d1" ) long ) =
 "\tinline\n"
 "\tdivsl.l\td1,d1:d0\n"
 "\teinline" ;









 extern size_t _nalloc ;

 struct __exitfuncs {
 struct __exitfuncs * next ;
 void ( * func ) ( void ) ;
 } ;
#line 21 "stddef.h"
 typedef long ptrdiff_t ;
#line 73 "sys/uio.h"
#pragma amiga-align




 struct iovec
 {
 __APTR iov_base ;
 size_t iov_len ;
 } ;








#pragma default-align
#line 98 "sys/socket.h"
#pragma amiga-align











 typedef unsigned char sa_family_t ;
 typedef unsigned long socklen_t ;













































 struct linger {
 __LONG l_onoff ;
 __LONG l_linger ;
 } ;












































 struct sockaddr {
 __UBYTE sa_len ;
 sa_family_t sa_family ;
 __UBYTE sa_data [ 14 ] ;
 } ;





 struct sockproto {
 __UWORD sp_family ;
 __UWORD sp_protocol ;
 } ;



































































 struct msghdr {
 __APTR msg_name ;
 socklen_t msg_namelen ;
 struct iovec * msg_iov ;
 __ULONG msg_iovlen ;
 __APTR msg_control ;
 socklen_t msg_controllen ;
 __LONG msg_flags ;
 } ;
















 struct cmsghdr {
 socklen_t cmsg_len ;
 __LONG cmsg_level ;
 __LONG cmsg_type ;

 } ;












































 typedef unsigned long fd_mask ;






 typedef struct fd_set {
 fd_mask fds_bits [ ( ( ( 256 ) + ( ( ( sizeof ( fd_mask ) * 8 ) ) - 1 ) ) / ( ( sizeof ( fd_mask ) * 8 ) ) ) ] ;
 } fd_set ;
















#pragma default-align
#line 73 "netinet/in.h"
#pragma amiga-align












 typedef unsigned long in_addr_t ;
 typedef unsigned short in_port_t ;


































 struct in_addr {
 in_addr_t s_addr ;
 } ;













































 struct sockaddr_in {
 __UBYTE sin_len ;
 sa_family_t sin_family ;
 in_port_t sin_port ;
 struct in_addr sin_addr ;
 __UBYTE sin_zero [ 8 ] ;
 } ;








 struct ip_opts {
 struct in_addr ip_dst ;
 __UBYTE ip_options [ 40 ] ;
 } ;





























 struct ip_mreq {
 struct in_addr imr_multiaddr ;
 struct in_addr imr_interface ;
 } ;










































#pragma default-align
#line 110 "net/if.h"
#pragma amiga-align

















 struct if_data {

 __UBYTE ifi_type ;
 __UBYTE ifi_addrlen ;
 __UBYTE ifi_hdrlen ;
 __ULONG ifi_mtu ;
 __ULONG ifi_metric ;
 __ULONG ifi_baudrate ;

 __ULONG ifi_ipackets ;
 __ULONG ifi_ierrors ;
 __ULONG ifi_opackets ;
 __ULONG ifi_oerrors ;
 __ULONG ifi_collisions ;
 __ULONG ifi_ibytes ;
 __ULONG ifi_obytes ;
 __ULONG ifi_imcasts ;
 __ULONG ifi_omcasts ;
 __ULONG ifi_iqdrops ;
 __ULONG ifi_noproto ;
 struct timeval ifi_lastchange ;
 } ;

 struct ifqueue {
 __APTR ifq_head ;
 __APTR ifq_tail ;
 __LONG ifq_len ;
 __LONG ifq_maxlen ;
 __LONG ifq_drops ;
 } ;

 struct ifnet {
 __STRPTR if_name ;
 struct ifnet * if_next ;
 struct ifaddr * if_addrlist ;
 __LONG if_pcount ;
 __APTR if_bpf ;
 __UWORD if_index ;
 __WORD if_unit ;
 __WORD if_timer ;
 __UWORD if_flags ;
 struct if_data if_data ;

 __APTR if_init ;
 __APTR if_output ;
 __APTR if_start ;
 __APTR if_done ;
 __APTR if_ioctl ;
 __APTR if_reset ;
 __APTR if_watchdog ;
 struct ifqueue if_snd ;
 } ;















































 struct ifaddr {
 struct sockaddr * ifa_addr ;
 struct sockaddr * ifa_dstaddr ;

 struct sockaddr * ifa_netmask ;
 struct ifnet * ifa_ifp ;
 struct ifaddr * ifa_next ;
 __APTR ifa_rtrequest ;
 __UWORD ifa_flags ;
 __WORD ifa_refcnt ;
 __LONG ifa_metric ;
 } ;






 struct if_msghdr {
 __UWORD ifm_msglen ;
 __UBYTE ifm_version ;
 __UBYTE ifm_type ;
 __LONG ifm_addrs ;
 __LONG ifm_flags ;
 __UWORD ifm_index ;
 struct if_data ifm_data ;
 } ;





 struct ifa_msghdr {
 __UWORD ifam_msglen ;
 __UBYTE ifam_version ;
 __UBYTE ifam_type ;
 __LONG ifam_addrs ;
 __LONG ifam_flags ;
 __UWORD ifam_index ;
 __LONG ifam_metric ;
 } ;







 struct ifreq {

 __TEXT ifr_name [ 16 ] ;
 union {
 struct sockaddr ifru_addr ;
 struct sockaddr ifru_dstaddr ;
 struct sockaddr ifru_broadaddr ;
 __WORD ifru_flags ;
 __LONG ifru_metric ;
 __APTR ifru_data ;
 } ifr_ifru ;






 } ;

 struct ifaliasreq {
 __TEXT ifra_name [ 16 ] ;
 struct sockaddr ifra_addr ;
 struct sockaddr ifra_broadaddr ;
 struct sockaddr ifra_mask ;
 } ;







 struct ifconf {
 __LONG ifc_len ;
 union {
 __APTR ifcu_buf ;
 struct ifreq * ifcu_req ;
 } ifc_ifcu ;


 } ;








#pragma default-align
#line 73 "net/if_arp.h"
#pragma amiga-align














 struct arphdr {
 __UWORD ar_hrd ;


 __UWORD ar_pro ;
 __UBYTE ar_hln ;
 __UBYTE ar_pln ;
 __UWORD ar_op ;
















 } ;




 struct arpreq {
 struct sockaddr arp_pa ;
 struct sockaddr arp_ha ;
 __LONG arp_flags ;
 } ;














#pragma default-align
#line 73 "sys/mbuf.h"
#pragma amiga-align







































 struct m_hdr {
 struct mbuf * mh_next ;
 struct mbuf * mh_nextpkt ;
 __APTR mh_data ;
 __LONG mh_len ;
 __WORD mh_type ;
 __WORD mh_flags ;
 } ;


 struct pkthdr {
 struct ifnet * rcvif ;
 __LONG len ;
 } ;


 struct m_ext {
 __APTR ext_buf ;
 __APTR ext_free ;
 __ULONG ext_size ;
 } ;

 struct mbuf {
 struct m_hdr m_hdr ;
 union {
 struct {
 struct pkthdr MH_pkthdr ;
 union {
 struct m_ext MH_ext ;
 __UBYTE MH_databuf [ ( ( 128 - sizeof ( struct m_hdr ) ) - sizeof ( struct pkthdr ) ) ] ;
 } MH_dat ;
 } MH ;
 __UBYTE M_databuf [ ( 128 - sizeof ( struct m_hdr ) ) ] ;
 } M_dat ;
 } ;






























 struct mbstat {
 __ULONG m_mbufs ;
 __ULONG m_clusters ;
 __ULONG m_spare ;
 __ULONG m_clfree ;
 __ULONG m_drops ;
 __ULONG m_wait ;
 __ULONG m_drain ;
 } ;








#pragma default-align
#line 64 "libraries/bsdsocket.h"
#pragma amiga-align














































































































































































































































 struct LogHookMessage
 {
 LONG lhm_Size ;
 LONG lhm_Priority ;
 struct DateStamp
 lhm_Date ;

 STRPTR lhm_Tag ;

 ULONG lhm_ID ;

 STRPTR lhm_Message ;

 } ;











































































































 struct InterfaceHardwareAddress
 {
 LONG iha_Length ;
 UBYTE * iha_Address ;
 } ;








































































































































































































 struct SANA2CopyStats
 {
 ULONG s2cs_DMAIn ;

 ULONG s2cs_DMAOut ;


 ULONG s2cs_ByteIn ;

 ULONG s2cs_ByteOut ;


 ULONG s2cs_WordOut ;

 } ;




















 typedef struct
 {
 ULONG sbq_High ;
 ULONG sbq_Low ;
 } SBQUAD_T ;





































 struct ConnectMonitorMsg
 {
 LONG cmm_Size ;

 STRPTR cmm_Caller ;


 LONG cmm_Socket ;

 struct sockaddr *
 cmm_Name ;

 LONG cmm_NameLen ;
 } ;



 struct BindMonitorMsg
 {
 LONG bmm_Size ;

 STRPTR bmm_Caller ;


 LONG bmm_Socket ;

 struct sockaddr *
 bmm_Name ;
 LONG bmm_NameLen ;
 } ;


 struct SendMonitorMessage
 {
 LONG smm_Size ;
 STRPTR smm_Caller ;


 LONG smm_Socket ;

 APTR smm_Buffer ;
 LONG smm_Len ;
 LONG smm_Flags ;

 struct sockaddr *
 smm_To ;

 LONG smm_ToLen ;


 struct msghdr * smm_Msg ;

 } ;



 struct TCPConnectMonitorMessage
 {
 LONG tcmm_Size ;
 struct in_addr *
 tcmm_Src ;
 struct in_addr *
 tcmm_Dst ;
 struct tcphdr * tcmm_TCP ;
 } ;


 struct UDPMonitorMessage
 {
 LONG umm_Size ;
 struct in_addr *
 umm_Src ;
 struct in_addr *
 umm_Dst ;
 struct udphdr * umm_UDP ;
 } ;


 struct ICMPMonitorMessage
 {
 LONG imm_Size ;
 struct in_addr *
 imm_Src ;
 struct in_addr *
 imm_Dst ;
 struct icmp * imm_ICMP ;
 } ;


 struct PacketMonitorMessage
 {
 LONG pmm_Size ;
 LONG pmm_Direction ;

 APTR pmm_LinkLayerData ;




 LONG pmm_LinkLayerSize ;


 APTR pmm_PacketData ;
 LONG pmm_PacketSize ;
 } ;



















































 struct protocol_connection_data
 {
 struct in_addr
 pcd_foreign_address ;
 UWORD pcd_foreign_port ;
 struct in_addr
 pcd_local_address ;
 UWORD pcd_local_port ;
 ULONG pcd_receive_queue_size ;
 ULONG pcd_send_queue_size ;
 LONG pcd_tcp_state ;
 } ;









 struct AddressAllocationMessage
 {
 struct Message
 aam_Message ;
 LONG aam_Reserved ;
 LONG aam_Result ;

 LONG aam_Version ;

 LONG aam_Protocol ;

 char aam_InterfaceName [ 16 ] ;


 LONG aam_Timeout ;


 ULONG aam_LeaseTime ;


 ULONG aam_RequestedAddress ;


 STRPTR aam_ClientIdentifier ;

 ULONG aam_Address ;


 ULONG aam_ServerAddress ;
 ULONG aam_SubnetMask ;


 STRPTR aam_NAKMessage ;


 LONG aam_NAKMessageSize ;


 ULONG * aam_RouterTable ;

 LONG aam_RouterTableSize ;


 ULONG * aam_DNSTable ;

 LONG aam_DNSTableSize ;



 ULONG * aam_StaticRouteTable ;

 LONG aam_StaticRouteTableSize ;



 STRPTR aam_HostName ;


 LONG aam_HostNameSize ;


 STRPTR aam_DomainName ;


 LONG aam_DomainNameSize ;

 UBYTE * aam_BOOTPMessage ;

 LONG aam_BOOTPMessageSize ;

 struct DateStamp *
 aam_LeaseExpires ;




 BOOL aam_Unicast ;




 } ;

















































































































































 struct DomainNameServerNode
 {
 struct MinNode
 dnsn_MinNode ;
 LONG dnsn_Size ;
 STRPTR dnsn_Address ;


 LONG dnsn_UseCount ;


 } ;















 struct IPFilterMsg
 {
 LONG ifm_Size ;
 struct ip * ifm_IP ;
 LONG ifm_IPLength ;
 struct ifnet * ifm_Interface ;


 LONG ifm_Direction ;

 struct mbuf * ifm_Packet ;

 } ;









 struct NetShutdownMessage
 {
 struct Message nsm_Message ;

 ULONG nsm_Command ;

 APTR nsm_Data ;
 ULONG nsm_Length ;

 LONG nsm_Error ;

 ULONG nsm_Actual ;
 } ;





































 struct NetControlPort
 {
 struct MsgPort ncp_Port ;
 ULONG ncp_Magic ;
 } ;












 struct RoadshowDataNode
 {
 struct MinNode rdn_MinNode ;

 STRPTR rdn_Name ;
 UWORD rdn_Flags ;

 WORD rdn_Type ;

 ULONG rdn_Length ;
 APTR rdn_Data ;
 } ;

















 struct ErrorHookMsg
 {
 ULONG ehm_Size ;

 ULONG ehm_Action ;

 LONG ehm_Code ;
 } ;











































 struct DaemonMessage
 {
 struct Message dm_Message ;
 ULONG dm_Pad1 ;
 ULONG dm_Pad2 ;
 LONG dm_ID ;


 ULONG dm_Pad3 ;
 UBYTE dm_Family ;
 UBYTE dm_Type ;
 } ;








#pragma default-align
#line 69 "net/radix.h"
#pragma amiga-align








 struct radix_node {
 struct radix_mask * rn_mklist ;
 struct radix_node * rn_p ;
 __WORD rn_b ;
 __UBYTE rn_bmask ;
 __UBYTE rn_flags ;



 union {
 struct {
 __APTR rn_Key ;
 __APTR rn_Mask ;
 struct radix_node * rn_Dupedkey ;
 } rn_leaf ;
 struct {
 __LONG rn_Off ;
 struct radix_node * rn_L ;
 struct radix_node * rn_R ;
 } rn_node ;
 } rn_u ;
 } ;












 struct radix_mask {
 __WORD rm_b ;
 __UBYTE rm_unused ;
 __UBYTE rm_flags ;
 struct radix_mask * rm_mklist ;
 union {
 __APTR rmu_mask ;
 struct radix_node * rmu_leaf ;
 } rm_rmu ;
 __LONG rm_refs ;
 } ;




 struct radix_node_head {
 struct radix_node * rnh_treetop ;
 __LONG rnh_addrsize ;
 __LONG rnh_pktsize ;
 __APTR rnh_addaddr ;
 __APTR rnh_addpkt ;
 __APTR rnh_deladdr ;
 __APTR rnh_delpkt ;
 __APTR rnh_matchaddr ;
 __APTR rnh_lookup ;
 __APTR rnh_matchpkt ;
 __APTR rnh_walktree ;
 struct radix_node rnh_nodes [ 3 ] ;
 } ;








#pragma default-align
#line 85 "net/route.h"
#pragma amiga-align
















 struct route {
 struct rtentry * ro_rt ;
 struct sockaddr ro_dst ;
 } ;





 struct rt_metrics {
 __ULONG rmx_locks ;
 __ULONG rmx_mtu ;
 __ULONG rmx_hopcount ;
 __ULONG rmx_expire ;
 __ULONG rmx_recvpipe ;
 __ULONG rmx_sendpipe ;
 __ULONG rmx_ssthresh ;
 __ULONG rmx_rtt ;
 __ULONG rmx_rttvar ;
 __ULONG rmx_pksent ;
 } ;


















 struct rtentry {
 struct radix_node rt_nodes [ 2 ] ;


 struct sockaddr * rt_gateway ;
 __WORD rt_flags ;
 __WORD rt_refcnt ;
 __ULONG rt_use ;
 struct ifnet * rt_ifp ;
 struct ifaddr * rt_ifa ;
 struct sockaddr * rt_genmask ;
 __APTR rt_llinfo ;
 struct rt_metrics rt_rmx ;
 struct rtentry * rt_gwroute ;
 } ;





 struct ortentry {
 __ULONG rt_hash ;
 struct sockaddr rt_dst ;
 struct sockaddr rt_gateway ;
 __WORD rt_flags ;
 __WORD rt_refcnt ;
 __ULONG rt_use ;
 struct ifnet * rt_ifp ;
 } ;





















 struct rtstat {
 __WORD rts_badredirect ;
 __WORD rts_dynamic ;
 __WORD rts_newgateway ;
 __WORD rts_unreach ;
 __WORD rts_wildcard ;
 } ;



 struct rt_msghdr {
 __UWORD rtm_msglen ;
 __UBYTE rtm_version ;
 __UBYTE rtm_type ;
 __UWORD rtm_index ;
 __LONG rtm_flags ;
 __LONG rtm_addrs ;
 __LONG rtm_pid ;
 __LONG rtm_seq ;
 __LONG rtm_errno ;
 __LONG rtm_use ;
 __ULONG rtm_inits ;
 struct rt_metrics rtm_rmx ;
 } ;




















































 struct rt_addrinfo {
 __LONG rti_addrs ;
 struct sockaddr * rti_info [ 8 ] ;
 } ;

 struct route_cb {
 __LONG ip_count ;
 __LONG ns_count ;
 __LONG iso_count ;
 __LONG any_count ;
 } ;








#pragma default-align
#line 68 "sys/errno.h"
 extern int errno ;
#line 104 "netdb.h"
#pragma amiga-align












 struct hostent
 {
 __STRPTR h_name ;
 __STRPTR * h_aliases ;
 __LONG h_addrtype ;
 __LONG h_length ;
 __BYTE * * h_addr_list ;

 } ;





 struct netent
 {
 __STRPTR n_name ;
 __STRPTR * n_aliases ;
 __LONG n_addrtype ;
 in_addr_t n_net ;
 } ;

 struct servent
 {
 __STRPTR s_name ;
 __STRPTR * s_aliases ;
 __LONG s_port ;
 __STRPTR s_proto ;
 } ;

 struct protoent
 {
 __STRPTR p_name ;
 __STRPTR * p_aliases ;
 __LONG p_proto ;
 } ;

















































 struct addrinfo {
 int ai_flags ;
 int ai_family ;
 int ai_socktype ;
 int ai_protocol ;
 socklen_t ai_addrlen ;
 struct sockaddr * ai_addr ;
 char * ai_canonname ;
 struct addrinfo * ai_next ;
 } ;








#pragma default-align
#line 52 "proto/bsdsocket.h"
 extern struct Library * SocketBase ;
#line 61 "clib/bsdsocket_protos.h"
 LONG socket ( LONG domain , LONG type , LONG protocol ) ;
 LONG bind ( LONG sock , struct sockaddr * name , socklen_t namelen ) ;
 LONG listen ( LONG sock , LONG backlog ) ;
 LONG accept ( LONG sock , struct sockaddr * addr , socklen_t * addrlen ) ;
 LONG connect ( LONG sock , struct sockaddr * name , socklen_t namelen ) ;
 LONG sendto ( LONG sock , APTR buf , LONG len , LONG flags , struct sockaddr * to , socklen_t tolen ) ;
 LONG send ( LONG sock , APTR buf , LONG len , LONG flags ) ;
 LONG recvfrom ( LONG sock , APTR buf , LONG len , LONG flags , struct sockaddr * addr , socklen_t * addrlen ) ;
 LONG recv ( LONG sock , APTR buf , LONG len , LONG flags ) ;
 LONG shutdown ( LONG sock , LONG how ) ;
 LONG setsockopt ( LONG sock , LONG level , LONG optname , APTR optval , socklen_t optlen ) ;
 LONG getsockopt ( LONG sock , LONG level , LONG optname , APTR optval , socklen_t * optlen ) ;
 LONG getsockname ( LONG sock , struct sockaddr * name , socklen_t * namelen ) ;
 LONG getpeername ( LONG sock , struct sockaddr * name , socklen_t * namelen ) ;
 LONG IoctlSocket ( LONG sock , ULONG req , APTR argp ) ;
 LONG CloseSocket ( LONG sock ) ;
 LONG WaitSelect ( LONG nfds , APTR read_fds , APTR write_fds , APTR except_fds , struct timeval * _timeout , ULONG * signals ) ;
 void SetSocketSignals ( ULONG int_mask , ULONG io_mask , ULONG urgent_mask ) ;
 LONG getdtablesize ( void ) ;
 LONG ObtainSocket ( LONG id , LONG domain , LONG type , LONG protocol ) ;
 LONG ReleaseSocket ( LONG sock , LONG id ) ;
 LONG ReleaseCopyOfSocket ( LONG sock , LONG id ) ;
 LONG Errno ( void ) ;
 void SetErrnoPtr ( APTR errno_ptr , LONG size ) ;
 STRPTR Inet_NtoA ( in_addr_t ip ) ;
 in_addr_t inet_addr ( STRPTR cp ) ;
 in_addr_t Inet_LnaOf ( in_addr_t in ) ;
 in_addr_t Inet_NetOf ( in_addr_t in ) ;
 in_addr_t Inet_MakeAddr ( in_addr_t net , in_addr_t host ) ;
 in_addr_t inet_network ( STRPTR cp ) ;
 struct hostent * gethostbyname ( STRPTR name ) ;
 struct hostent * gethostbyaddr ( STRPTR addr , LONG len , LONG type ) ;
 struct netent * getnetbyname ( STRPTR name ) ;
 struct netent * getnetbyaddr ( in_addr_t net , LONG type ) ;
 struct servent * getservbyname ( STRPTR name , STRPTR proto ) ;
 struct servent * getservbyport ( LONG port , STRPTR proto ) ;
 struct protoent * getprotobyname ( STRPTR name ) ;
 struct protoent * getprotobynumber ( LONG proto ) ;
 void vsyslog ( LONG pri , STRPTR msg , APTR args ) ;
 void syslog ( LONG pri , STRPTR msg , LONG first_parameter , ... ) ;
 LONG Dup2Socket ( LONG old_socket , LONG new_socket ) ;
 LONG sendmsg ( LONG sock , struct msghdr * msg , LONG flags ) ;
 LONG recvmsg ( LONG sock , struct msghdr * msg , LONG flags ) ;
 LONG gethostname ( STRPTR name , LONG namelen ) ;
 in_addr_t gethostid ( void ) ;
 LONG SocketBaseTagList ( struct TagItem * tags ) ;
 LONG SocketBaseTags ( Tag first_tag , ... ) ;
 LONG GetSocketEvents ( ULONG * event_ptr ) ;


 LONG bpf_open ( LONG channel ) ;
 LONG bpf_close ( LONG channel ) ;
 LONG bpf_read ( LONG channel , APTR buffer , LONG len ) ;
 LONG bpf_write ( LONG channel , APTR buffer , LONG len ) ;
 LONG bpf_set_notify_mask ( LONG channel , ULONG signal_mask ) ;
 LONG bpf_set_interrupt_mask ( LONG channel , ULONG signal_mask ) ;
 LONG bpf_ioctl ( LONG channel , ULONG command , APTR buffer ) ;
 LONG bpf_data_waiting ( LONG channel ) ;

 LONG AddRouteTagList ( struct TagItem * tags ) ;
 LONG AddRouteTags ( Tag first_tag , ... ) ;
 LONG DeleteRouteTagList ( struct TagItem * tags ) ;
 LONG DeleteRouteTags ( Tag first_tag , ... ) ;
 void FreeRouteInfo ( struct rt_msghdr * buf ) ;
 struct rt_msghdr * GetRouteInfo ( LONG address_family , LONG flags ) ;

 LONG AddInterfaceTagList ( STRPTR interface_name , STRPTR device_name , LONG unit , struct TagItem * tags ) ;
 LONG AddInterfaceTags ( STRPTR interface_name , STRPTR device_name , LONG unit , Tag first_tag , ... ) ;
 LONG ConfigureInterfaceTagList ( STRPTR interface_name , struct TagItem * tags ) ;
 LONG ConfigureInterfaceTags ( STRPTR interface_name , Tag first_tag , ... ) ;
 void ReleaseInterfaceList ( struct List * list ) ;
 struct List * ObtainInterfaceList ( void ) ;
 LONG QueryInterfaceTagList ( STRPTR interface_name , struct TagItem * tags ) ;
 LONG QueryInterfaceTags ( STRPTR interface_name , Tag first_tag , ... ) ;
 LONG CreateAddrAllocMessageA ( LONG version , LONG protocol , STRPTR interface_name , struct AddressAllocationMessage * * result_ptr , struct TagItem * tags ) ;
 LONG CreateAddrAllocMessage ( LONG version , LONG protocol , STRPTR interface_name , struct AddressAllocationMessage * * result_ptr , Tag first_tag , ... ) ;
 void DeleteAddrAllocMessage ( struct AddressAllocationMessage * aam ) ;
 void BeginInterfaceConfig ( struct AddressAllocationMessage * message ) ;
 void AbortInterfaceConfig ( struct AddressAllocationMessage * message ) ;

 LONG AddNetMonitorHookTagList ( LONG type , struct Hook * hook , struct TagItem * tags ) ;
 LONG AddNetMonitorHookTags ( LONG type , struct Hook * hook , Tag first_tag , ... ) ;
 void RemoveNetMonitorHook ( struct Hook * hook ) ;

 LONG GetNetworkStatistics ( LONG type , LONG version , APTR destination , LONG size ) ;

 LONG AddDomainNameServer ( STRPTR address ) ;
 LONG RemoveDomainNameServer ( STRPTR address ) ;
 void ReleaseDomainNameServerList ( struct List * list ) ;
 struct List * ObtainDomainNameServerList ( void ) ;

 void setnetent ( LONG stay_open ) ;
 void endnetent ( void ) ;
 struct netent * getnetent ( void ) ;
 void setprotoent ( LONG stay_open ) ;
 void endprotoent ( void ) ;
 struct protoent * getprotoent ( void ) ;
 void setservent ( LONG stay_open ) ;
 void endservent ( void ) ;
 struct servent * getservent ( void ) ;

 LONG inet_aton ( STRPTR cp , struct in_addr * addr ) ;
 STRPTR inet_ntop ( LONG af , APTR src , STRPTR dst , LONG size ) ;
 LONG inet_pton ( LONG af , STRPTR src , APTR dst ) ;
 LONG In_LocalAddr ( in_addr_t address ) ;
 LONG In_CanForward ( in_addr_t address ) ;

 struct mbuf * mbuf_copym ( struct mbuf * m , LONG off , LONG len ) ;
 LONG mbuf_copyback ( struct mbuf * m , LONG off , LONG len , APTR cp ) ;
 LONG mbuf_copydata ( struct mbuf * m , LONG off , LONG len , APTR cp ) ;
 struct mbuf * mbuf_free ( struct mbuf * m ) ;
 void mbuf_freem ( struct mbuf * m ) ;
 struct mbuf * mbuf_get ( void ) ;
 struct mbuf * mbuf_gethdr ( void ) ;
 struct mbuf * mbuf_prepend ( struct mbuf * m , LONG len ) ;
 LONG mbuf_cat ( struct mbuf * m , struct mbuf * n ) ;
 LONG mbuf_adj ( struct mbuf * mp , LONG req_len ) ;
 struct mbuf * mbuf_pullup ( struct mbuf * m , LONG len ) ;

 BOOL ProcessIsServer ( struct Process * pr ) ;
 LONG ObtainServerSocket ( void ) ;

 BOOL GetDefaultDomainName ( STRPTR buffer , LONG buffer_size ) ;
 void SetDefaultDomainName ( STRPTR buffer ) ;

 struct List * ObtainRoadshowData ( LONG access ) ;
 void ReleaseRoadshowData ( struct List * list ) ;
 BOOL ChangeRoadshowData ( struct List * list , STRPTR name , ULONG length , APTR data ) ;

 LONG RemoveInterface ( STRPTR interface_name , LONG force ) ;

 struct hostent * gethostbyname_r ( STRPTR name , struct hostent * hp , APTR buf , ULONG buflen , LONG * he ) ;
 struct hostent * gethostbyaddr_r ( STRPTR addr , LONG len , LONG type , struct hostent * hp , APTR buf , ULONG buflen , LONG * he ) ;


 void freeaddrinfo ( struct addrinfo * ai ) ;
 LONG getaddrinfo ( STRPTR hostname , STRPTR servname , struct addrinfo * hints , struct addrinfo * * res ) ;
 STRPTR gai_strerror ( LONG errnum ) ;
 LONG getnameinfo ( struct sockaddr * sa , ULONG salen , STRPTR host , ULONG hostlen , STRPTR serv , ULONG servlen , ULONG flags ) ;
#line 27 "inline/bsdsocket_protos.h"
 LONG __socket ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG domain , __reg ( "d1" ) LONG type , __reg ( "d2" ) LONG protocol ) = "\tjsr\t-30(a6)" ;


 LONG __bind ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "a0" ) struct sockaddr * name , __reg ( "d1" ) LONG namelen ) = "\tjsr\t-36(a6)" ;


 LONG __listen ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "d1" ) LONG backlog ) = "\tjsr\t-42(a6)" ;


 LONG __accept ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "a0" ) struct sockaddr * addr , __reg ( "a1" ) socklen_t * addrlen ) = "\tjsr\t-48(a6)" ;


 LONG __connect ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "a0" ) struct sockaddr * name , __reg ( "d1" ) LONG namelen ) = "\tjsr\t-54(a6)" ;


 LONG __sendto ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "a0" ) APTR buf , __reg ( "d1" ) LONG len , __reg ( "d2" ) LONG flags , __reg ( "a1" ) struct sockaddr * to , __reg ( "d3" ) LONG tolen ) = "\tjsr\t-60(a6)" ;


 LONG __send ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "a0" ) APTR buf , __reg ( "d1" ) LONG len , __reg ( "d2" ) LONG flags ) = "\tjsr\t-66(a6)" ;


 LONG __recvfrom ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "a0" ) APTR buf , __reg ( "d1" ) LONG len , __reg ( "d2" ) LONG flags , __reg ( "a1" ) struct sockaddr * addr , __reg ( "a2" ) socklen_t * addrlen ) = "\tjsr\t-72(a6)" ;


 LONG __recv ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "a0" ) APTR buf , __reg ( "d1" ) LONG len , __reg ( "d2" ) LONG flags ) = "\tjsr\t-78(a6)" ;


 LONG __shutdown ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "d1" ) LONG how ) = "\tjsr\t-84(a6)" ;


 LONG __setsockopt ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "d1" ) LONG level , __reg ( "d2" ) LONG optname , __reg ( "a0" ) APTR optval , __reg ( "d3" ) LONG optlen ) = "\tjsr\t-90(a6)" ;


 LONG __getsockopt ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "d1" ) LONG level , __reg ( "d2" ) LONG optname , __reg ( "a0" ) APTR optval , __reg ( "a1" ) socklen_t * optlen ) = "\tjsr\t-96(a6)" ;


 LONG __getsockname ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "a0" ) struct sockaddr * name , __reg ( "a1" ) socklen_t * namelen ) = "\tjsr\t-102(a6)" ;


 LONG __getpeername ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "a0" ) struct sockaddr * name , __reg ( "a1" ) socklen_t * namelen ) = "\tjsr\t-108(a6)" ;


 LONG __IoctlSocket ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "d1" ) ULONG req , __reg ( "a0" ) APTR argp ) = "\tjsr\t-114(a6)" ;


 LONG __CloseSocket ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock ) = "\tjsr\t-120(a6)" ;


 LONG __WaitSelect ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG nfds , __reg ( "a0" ) APTR read_fds , __reg ( "a1" ) APTR write_fds , __reg ( "a2" ) APTR except_fds , __reg ( "a3" ) struct __timeval * _timeout , __reg ( "d1" ) ULONG * signals ) = "\tjsr\t-126(a6)" ;


 void __SetSocketSignals ( __reg ( "a6" ) void * , __reg ( "d0" ) ULONG int_mask , __reg ( "d1" ) ULONG io_mask , __reg ( "d2" ) ULONG urgent_mask ) = "\tjsr\t-132(a6)" ;


 LONG __getdtablesize ( __reg ( "a6" ) void * ) = "\tjsr\t-138(a6)" ;


 LONG __ObtainSocket ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG id , __reg ( "d1" ) LONG domain , __reg ( "d2" ) LONG type , __reg ( "d3" ) LONG protocol ) = "\tjsr\t-144(a6)" ;


 LONG __ReleaseSocket ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "d1" ) LONG id ) = "\tjsr\t-150(a6)" ;


 LONG __ReleaseCopyOfSocket ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "d1" ) LONG id ) = "\tjsr\t-156(a6)" ;


 LONG __Errno ( __reg ( "a6" ) void * ) = "\tjsr\t-162(a6)" ;


 void __SetErrnoPtr ( __reg ( "a6" ) void * , __reg ( "a0" ) APTR errno_ptr , __reg ( "d0" ) LONG size ) = "\tjsr\t-168(a6)" ;


 STRPTR __Inet_NtoA ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG ip ) = "\tjsr\t-174(a6)" ;


 in_addr_t __inet_addr ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR cp ) = "\tjsr\t-180(a6)" ;


 in_addr_t __Inet_LnaOf ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG in ) = "\tjsr\t-186(a6)" ;


 in_addr_t __Inet_NetOf ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG in ) = "\tjsr\t-192(a6)" ;


 in_addr_t __Inet_MakeAddr ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG net , __reg ( "d1" ) LONG host ) = "\tjsr\t-198(a6)" ;


 in_addr_t __inet_network ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR cp ) = "\tjsr\t-204(a6)" ;


 struct hostent * __gethostbyname ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR name ) = "\tjsr\t-210(a6)" ;


 struct hostent * __gethostbyaddr ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR addr , __reg ( "d0" ) LONG len , __reg ( "d1" ) LONG type ) = "\tjsr\t-216(a6)" ;


 struct netent * __getnetbyname ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR name ) = "\tjsr\t-222(a6)" ;


 struct netent * __getnetbyaddr ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG net , __reg ( "d1" ) LONG type ) = "\tjsr\t-228(a6)" ;


 struct servent * __getservbyname ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR name , __reg ( "a1" ) STRPTR proto ) = "\tjsr\t-234(a6)" ;


 struct servent * __getservbyport ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG port , __reg ( "a0" ) STRPTR proto ) = "\tjsr\t-240(a6)" ;


 struct protoent * __getprotobyname ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR name ) = "\tjsr\t-246(a6)" ;


 struct protoent * __getprotobynumber ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG proto ) = "\tjsr\t-252(a6)" ;


 void __vsyslog ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG pri , __reg ( "a0" ) STRPTR msg , __reg ( "a1" ) APTR args ) = "\tjsr\t-258(a6)" ;



 void __syslog ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG pri , __reg ( "a0" ) STRPTR msg , LONG args , ... ) = "\tmove.l\ta1,-(a7)\n\tlea\t4(a7),a1\n\tjsr\t-258(a6)\n\tmovea.l\t(a7)+,a1" ;



 LONG __Dup2Socket ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG old_socket , __reg ( "d1" ) LONG new_socket ) = "\tjsr\t-264(a6)" ;


 LONG __sendmsg ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "a0" ) struct msghdr * msg , __reg ( "d1" ) LONG flags ) = "\tjsr\t-270(a6)" ;


 LONG __recvmsg ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG sock , __reg ( "a0" ) struct msghdr * msg , __reg ( "d1" ) LONG flags ) = "\tjsr\t-276(a6)" ;


 LONG __gethostname ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR name , __reg ( "d0" ) LONG namelen ) = "\tjsr\t-282(a6)" ;


 in_addr_t __gethostid ( __reg ( "a6" ) void * ) = "\tjsr\t-288(a6)" ;


 LONG __SocketBaseTagList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct TagItem * tags ) = "\tjsr\t-294(a6)" ;



 LONG __SocketBaseTags ( __reg ( "a6" ) void * , Tag tags , ... ) = "\tmove.l\ta0,-(a7)\n\tlea\t4(a7),a0\n\tjsr\t-294(a6)\n\tmovea.l\t(a7)+,a0" ;



 LONG __GetSocketEvents ( __reg ( "a6" ) void * , __reg ( "a0" ) ULONG * event_ptr ) = "\tjsr\t-300(a6)" ;


 LONG __bpf_open ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG channel ) = "\tjsr\t-366(a6)" ;


 LONG __bpf_close ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG channel ) = "\tjsr\t-372(a6)" ;


 LONG __bpf_read ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG channel , __reg ( "a0" ) APTR buffer , __reg ( "d1" ) LONG len ) = "\tjsr\t-378(a6)" ;


 LONG __bpf_write ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG channel , __reg ( "a0" ) APTR buffer , __reg ( "d1" ) LONG len ) = "\tjsr\t-384(a6)" ;


 LONG __bpf_set_notify_mask ( __reg ( "a6" ) void * , __reg ( "d1" ) LONG channel , __reg ( "d0" ) ULONG signal_mask ) = "\tjsr\t-390(a6)" ;


 LONG __bpf_set_interrupt_mask ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG channel , __reg ( "d1" ) ULONG signal_mask ) = "\tjsr\t-396(a6)" ;


 LONG __bpf_ioctl ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG channel , __reg ( "d1" ) ULONG command , __reg ( "a0" ) APTR buffer ) = "\tjsr\t-402(a6)" ;


 LONG __bpf_data_waiting ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG channel ) = "\tjsr\t-408(a6)" ;


 LONG __AddRouteTagList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct TagItem * tags ) = "\tjsr\t-414(a6)" ;



 LONG __AddRouteTags ( __reg ( "a6" ) void * , Tag tags , ... ) = "\tmove.l\ta0,-(a7)\n\tlea\t4(a7),a0\n\tjsr\t-414(a6)\n\tmovea.l\t(a7)+,a0" ;



 LONG __DeleteRouteTagList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct TagItem * tags ) = "\tjsr\t-420(a6)" ;



 LONG __DeleteRouteTags ( __reg ( "a6" ) void * , Tag tags , ... ) = "\tmove.l\ta0,-(a7)\n\tlea\t4(a7),a0\n\tjsr\t-420(a6)\n\tmovea.l\t(a7)+,a0" ;



 void __FreeRouteInfo ( __reg ( "a6" ) void * , __reg ( "a0" ) struct rt_msghdr * buf ) = "\tjsr\t-432(a6)" ;


 struct rt_msghdr * __GetRouteInfo ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG address_family , __reg ( "d1" ) LONG flags ) = "\tjsr\t-438(a6)" ;


 LONG __AddInterfaceTagList ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR interface_name , __reg ( "a1" ) STRPTR device_name , __reg ( "d0" ) LONG unit , __reg ( "a2" ) struct TagItem * tags ) = "\tjsr\t-444(a6)" ;



 LONG __AddInterfaceTags ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR interface_name , __reg ( "a1" ) STRPTR device_name , __reg ( "d0" ) LONG unit , Tag tags , ... ) = "\tmove.l\ta2,-(a7)\n\tlea\t4(a7),a2\n\tjsr\t-444(a6)\n\tmovea.l\t(a7)+,a2" ;



 LONG __ConfigureInterfaceTagList ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR interface_name , __reg ( "a1" ) struct TagItem * tags ) = "\tjsr\t-450(a6)" ;



 LONG __ConfigureInterfaceTags ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR interface_name , Tag tags , ... ) = "\tmove.l\ta1,-(a7)\n\tlea\t4(a7),a1\n\tjsr\t-450(a6)\n\tmovea.l\t(a7)+,a1" ;



 void __ReleaseInterfaceList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * list ) = "\tjsr\t-456(a6)" ;


 struct List * __ObtainInterfaceList ( __reg ( "a6" ) void * ) = "\tjsr\t-462(a6)" ;


 LONG __QueryInterfaceTagList ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR interface_name , __reg ( "a1" ) struct TagItem * tags ) = "\tjsr\t-468(a6)" ;



 LONG __QueryInterfaceTags ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR interface_name , Tag tags , ... ) = "\tmove.l\ta1,-(a7)\n\tlea\t4(a7),a1\n\tjsr\t-468(a6)\n\tmovea.l\t(a7)+,a1" ;



 LONG __CreateAddrAllocMessageA ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG version , __reg ( "d1" ) LONG protocol , __reg ( "a0" ) STRPTR interface_name , __reg ( "a1" ) struct AddressAllocationMessage * * result_ptr , __reg ( "a2" ) struct TagItem * tags ) = "\tjsr\t-474(a6)" ;



 LONG __CreateAddrAllocMessage ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG version , __reg ( "d1" ) LONG protocol , __reg ( "a0" ) STRPTR interface_name , __reg ( "a1" ) struct AddressAllocationMessage * * result_ptr , Tag tags , ... ) = "\tmove.l\ta2,-(a7)\n\tlea\t4(a7),a2\n\tjsr\t-474(a6)\n\tmovea.l\t(a7)+,a2" ;



 void __DeleteAddrAllocMessage ( __reg ( "a6" ) void * , __reg ( "a0" ) struct AddressAllocationMessage * aam ) = "\tjsr\t-480(a6)" ;


 void __BeginInterfaceConfig ( __reg ( "a6" ) void * , __reg ( "a0" ) struct AddressAllocationMessage * message ) = "\tjsr\t-486(a6)" ;


 void __AbortInterfaceConfig ( __reg ( "a6" ) void * , __reg ( "a0" ) struct AddressAllocationMessage * message ) = "\tjsr\t-492(a6)" ;


 LONG __AddNetMonitorHookTagList ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG type , __reg ( "a0" ) struct Hook * hook , __reg ( "a1" ) struct TagItem * tags ) = "\tjsr\t-498(a6)" ;



 LONG __AddNetMonitorHookTags ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG type , __reg ( "a0" ) struct Hook * hook , Tag tags , ... ) = "\tmove.l\ta1,-(a7)\n\tlea\t4(a7),a1\n\tjsr\t-498(a6)\n\tmovea.l\t(a7)+,a1" ;



 void __RemoveNetMonitorHook ( __reg ( "a6" ) void * , __reg ( "a0" ) struct Hook * hook ) = "\tjsr\t-504(a6)" ;


 LONG __GetNetworkStatistics ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG type , __reg ( "d1" ) LONG version , __reg ( "a0" ) APTR destination , __reg ( "d2" ) LONG size ) = "\tjsr\t-510(a6)" ;


 LONG __AddDomainNameServer ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR address ) = "\tjsr\t-516(a6)" ;


 LONG __RemoveDomainNameServer ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR address ) = "\tjsr\t-522(a6)" ;


 void __ReleaseDomainNameServerList ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * list ) = "\tjsr\t-528(a6)" ;


 struct List * __ObtainDomainNameServerList ( __reg ( "a6" ) void * ) = "\tjsr\t-534(a6)" ;


 void __setnetent ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG stay_open ) = "\tjsr\t-540(a6)" ;


 void __endnetent ( __reg ( "a6" ) void * ) = "\tjsr\t-546(a6)" ;


 struct netent * __getnetent ( __reg ( "a6" ) void * ) = "\tjsr\t-552(a6)" ;


 void __setprotoent ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG stay_open ) = "\tjsr\t-558(a6)" ;


 void __endprotoent ( __reg ( "a6" ) void * ) = "\tjsr\t-564(a6)" ;


 struct protoent * __getprotoent ( __reg ( "a6" ) void * ) = "\tjsr\t-570(a6)" ;


 void __setservent ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG stay_open ) = "\tjsr\t-576(a6)" ;


 void __endservent ( __reg ( "a6" ) void * ) = "\tjsr\t-582(a6)" ;


 struct servent * __getservent ( __reg ( "a6" ) void * ) = "\tjsr\t-588(a6)" ;


 LONG __inet_aton ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR cp , __reg ( "a1" ) struct in_addr * addr ) = "\tjsr\t-594(a6)" ;


 STRPTR __inet_ntop ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG af , __reg ( "a0" ) APTR src , __reg ( "a1" ) STRPTR dst , __reg ( "d1" ) LONG size ) = "\tjsr\t-600(a6)" ;


 LONG __inet_pton ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG af , __reg ( "a0" ) STRPTR src , __reg ( "a1" ) APTR dst ) = "\tjsr\t-606(a6)" ;


 LONG __In_LocalAddr ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG address ) = "\tjsr\t-612(a6)" ;


 LONG __In_CanForward ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG address ) = "\tjsr\t-618(a6)" ;


 struct mbuf * __mbuf_copym ( __reg ( "a6" ) void * , __reg ( "a0" ) struct mbuf * m , __reg ( "d0" ) LONG off , __reg ( "d1" ) LONG len ) = "\tjsr\t-624(a6)" ;


 LONG __mbuf_copyback ( __reg ( "a6" ) void * , __reg ( "a0" ) struct mbuf * m , __reg ( "d0" ) LONG off , __reg ( "d1" ) LONG len , __reg ( "a1" ) APTR cp ) = "\tjsr\t-630(a6)" ;


 LONG __mbuf_copydata ( __reg ( "a6" ) void * , __reg ( "a0" ) struct mbuf * m , __reg ( "d0" ) LONG off , __reg ( "d1" ) LONG len , __reg ( "a1" ) APTR cp ) = "\tjsr\t-636(a6)" ;


 struct mbuf * __mbuf_free ( __reg ( "a6" ) void * , __reg ( "a0" ) struct mbuf * m ) = "\tjsr\t-642(a6)" ;


 void __mbuf_freem ( __reg ( "a6" ) void * , __reg ( "a0" ) struct mbuf * m ) = "\tjsr\t-648(a6)" ;


 struct mbuf * __mbuf_get ( __reg ( "a6" ) void * ) = "\tjsr\t-654(a6)" ;


 struct mbuf * __mbuf_gethdr ( __reg ( "a6" ) void * ) = "\tjsr\t-660(a6)" ;


 struct mbuf * __mbuf_prepend ( __reg ( "a6" ) void * , __reg ( "a0" ) struct mbuf * m , __reg ( "d0" ) LONG len ) = "\tjsr\t-666(a6)" ;


 LONG __mbuf_cat ( __reg ( "a6" ) void * , __reg ( "a0" ) struct mbuf * m , __reg ( "a1" ) struct mbuf * n ) = "\tjsr\t-672(a6)" ;


 LONG __mbuf_adj ( __reg ( "a6" ) void * , __reg ( "a0" ) struct mbuf * mp , __reg ( "d0" ) LONG req_len ) = "\tjsr\t-678(a6)" ;


 struct mbuf * __mbuf_pullup ( __reg ( "a6" ) void * , __reg ( "a0" ) struct mbuf * m , __reg ( "d0" ) LONG len ) = "\tjsr\t-684(a6)" ;


 BOOL __ProcessIsServer ( __reg ( "a6" ) void * , __reg ( "a0" ) struct Process * pr ) = "\tjsr\t-690(a6)" ;


 LONG __ObtainServerSocket ( __reg ( "a6" ) void * ) = "\tjsr\t-696(a6)" ;


 BOOL __GetDefaultDomainName ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR buffer , __reg ( "d0" ) LONG buffer_size ) = "\tjsr\t-702(a6)" ;


 void __SetDefaultDomainName ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR buffer ) = "\tjsr\t-708(a6)" ;


 struct List * __ObtainRoadshowData ( __reg ( "a6" ) void * , __reg ( "d0" ) LONG access ) = "\tjsr\t-714(a6)" ;


 void __ReleaseRoadshowData ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * list ) = "\tjsr\t-720(a6)" ;


 BOOL __ChangeRoadshowData ( __reg ( "a6" ) void * , __reg ( "a0" ) struct List * list , __reg ( "a1" ) STRPTR name , __reg ( "d0" ) ULONG length , __reg ( "a2" ) APTR data ) = "\tjsr\t-726(a6)" ;


 LONG __RemoveInterface ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR interface_name , __reg ( "d0" ) LONG force ) = "\tjsr\t-732(a6)" ;


 struct hostent * __gethostbyname_r ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR name , __reg ( "a1" ) struct hostent * hp , __reg ( "a2" ) APTR buf , __reg ( "d0" ) ULONG buflen , __reg ( "a3" ) LONG * he ) = "\tjsr\t-738(a6)" ;


 struct hostent * __gethostbyaddr_r ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR addr , __reg ( "d0" ) LONG len , __reg ( "d1" ) LONG type , __reg ( "a1" ) struct hostent * hp , __reg ( "a2" ) APTR buf , __reg ( "d2" ) ULONG buflen , __reg ( "a3" ) LONG * he ) = "\tjsr\t-744(a6)" ;


 void __freeaddrinfo ( __reg ( "a6" ) void * , __reg ( "a0" ) struct addrinfo * ai ) = "\tjsr\t-804(a6)" ;


 LONG __getaddrinfo ( __reg ( "a6" ) void * , __reg ( "a0" ) STRPTR hostname , __reg ( "a1" ) STRPTR servname , __reg ( "a2" ) struct addrinfo * hints , __reg ( "a3" ) struct addrinfo * * res ) = "\tjsr\t-810(a6)" ;


 STRPTR __gai_strerror ( __reg ( "a6" ) void * , __reg ( "a0" ) void * errnum ) = "\tjsr\t-816(a6)" ;


 LONG __getnameinfo ( __reg ( "a6" ) void * , __reg ( "a0" ) struct sockaddr * sa , __reg ( "d0" ) ULONG salen , __reg ( "a1" ) STRPTR host , __reg ( "d1" ) ULONG hostlen , __reg ( "a2" ) STRPTR serv , __reg ( "d2" ) ULONG servlen , __reg ( "d3" ) ULONG flags ) = "\tjsr\t-822(a6)" ;
#line 63 "sys/ioccom.h"
#pragma amiga-align









































#pragma default-align
#line 78 "sys/filio.h"
#pragma amiga-align




















#pragma default-align
#line 81 "sys/sockio.h"
#pragma amiga-align















































#pragma default-align
#line 4 "tempo.h"
 int tempo_apri ( void ) ;
 void tempo_chiudi ( void ) ;
 ULONG tempo_hz ( void ) ;
 unsigned long long tempo_ora ( void ) ;
#line 38 "RackA1.c"
 static const char versione [ ] = "$VER: RackA1 0.1 (06.12.2026) AmigaVSTRack Fase A1 - SkIzZoLFs / LfsCrew" ;

















 extern void stub_inizio ( void ) ;
 extern void stub_fine ( void ) ;
 extern ULONG stub_old ;
 extern ULONG stub_eventi ;
 extern UWORD stub_bit ;
 extern void server_asm ( void ) ;
 extern ULONG leggivbr ( void ) ;



 struct ArneCanali {
 struct SignalSemaphore ac_Sem ;
 UWORD ac_Versione ;
 UWORD ac_Pad ;
 char ac_Chi [ 16 ] [ 24 ] ;
 } ;

 struct Library * SocketBase = ( ( void * ) 0 ) ;


 static struct {
 int canale ;
 UWORD bit ;
 UWORD per ;
 UWORD vol ;
 ULONG nslot ;
 ULONG frame ;
 UBYTE * slot [ 64 ] ;
 UBYTE * silenzio ;

 volatile ULONG wr , pr , rd ;
 volatile LONG suona , prossimo ;
 volatile ULONG suonati , silenzi , buchi , eventi ;
 volatile UBYTE avviato ;

 volatile unsigned long long t_primo , t_ultimo ;
 volatile ULONG ev_misurati ;

 ULONG ev_visti ;
 volatile ULONG * p_eventi ;
 struct Task * task ;
 ULONG sigmask ;
 } M ;

 static UBYTE * stub_mem = ( ( void * ) 0 ) ;
 static ULONG stub_size = 0 ;
 static ULONG vbr = 0 ;
 static int vettore_messo = 0 , server_messo = 0 ;
 static struct Interrupt srv ;


 static int uguale ( const char * a , const char * b ) { while ( * a && * a == * b ) { a ++ ; b ++ ; } return * a == * b ; }

 static struct ArneCanali * registro ( void )
 {
 struct ArneCanali * ac ;
 __Forbid ( SysBase ) ;
 ac = ( struct ArneCanali * ) __FindSemaphore ( SysBase , ( ( STRPTR ) "ArneCanali" ) ) ;
 if ( ! ac ) {

 ac = __AllocMem ( SysBase , ( sizeof ( struct ArneCanali ) + 16 ) , ( ( 1UL << 0 ) | ( 1UL << 16 ) ) ) ;
 if ( ac ) {
 char * nm = ( char * ) ( ac + 1 ) ;
 __asm_strcpy ( nm , "ArneCanali" ) ;
 ac -> ac_Sem . ss_Link . ln_Name = nm ;
 ac -> ac_Versione = 1 ;
 __AddSemaphore ( SysBase , ( & ac -> ac_Sem ) ) ;
 }
 }
 __Permit ( SysBase ) ;
 return ac ;
 }

 static int prenota_canale ( int voluto )
 {
 struct ArneCanali * ac = registro ( ) ;
 UWORD d2 = ( * ( volatile UWORD * ) ( 0x00DFF202UL ) ) ;
 int c , scelto = - 1 ;
 if ( ! ac ) return - 1 ;
 __ObtainSemaphore ( SysBase , ( & ac -> ac_Sem ) ) ;
 if ( voluto >= 4 && voluto <= 15 ) {
 if ( ! ( d2 & ( 1U << ( voluto - 4 ) ) ) && ! ac -> ac_Chi [ voluto ] [ 0 ] ) scelto = voluto ;
 } else {

 for ( c = 14 ; c >= 5 ; c -- ) {
 if ( d2 & ( 1U << ( c - 4 ) ) ) continue ;
 if ( ac -> ac_Chi [ c ] [ 0 ] ) continue ;
 scelto = c ; break ;
 }
 }
 if ( scelto >= 0 ) __asm_strcpy ( ac -> ac_Chi [ scelto ] , "AmigaVSTRack" ) ;
 __ReleaseSemaphore ( SysBase , ( & ac -> ac_Sem ) ) ;
 return scelto ;
 }

 static void libera_canale ( int c )
 {
 struct ArneCanali * ac ;
 if ( c < 0 ) return ;
 __Forbid ( SysBase ) ;
 ac = ( struct ArneCanali * ) __FindSemaphore ( SysBase , ( ( STRPTR ) "ArneCanali" ) ) ;
 __Permit ( SysBase ) ;
 if ( ! ac ) return ;
 __ObtainSemaphore ( SysBase , ( & ac -> ac_Sem ) ) ;
 if ( uguale ( ac -> ac_Chi [ c ] , "AmigaVSTRack" ) ) ac -> ac_Chi [ c ] [ 0 ] = 0 ;
 __ReleaseSemaphore ( SysBase , ( & ac -> ac_Sem ) ) ;
 }


 static void pausa ( int n ) { int i ; for ( i = 0 ; i < n ; i ++ ) ( void ) ( * ( volatile UBYTE * ) 0x00BFE001UL ) ; }

 static void hw_blocco ( UBYTE * buf )
 {
 ( * ( volatile ULONG * ) ( ( 0x00DFF400UL + ( ULONG ) ( M . canale ) * 0x10UL + ( 0x0 ) ) ) ) = ( ULONG ) buf ;
 ( * ( volatile ULONG * ) ( ( 0x00DFF400UL + ( ULONG ) ( M . canale ) * 0x10UL + ( 0x4 ) ) ) ) = M . frame / 2 ;
 }

 static void hw_avvia ( void )
 {
 ( * ( volatile UWORD * ) ( 0x00DFF296UL ) ) = M . bit ;
 pausa ( 20 ) ;
 ( * ( volatile UWORD * ) ( 0x00DFF29CUL ) ) = M . bit ;
 ( * ( volatile UWORD * ) ( ( 0x00DFF400UL + ( ULONG ) ( M . canale ) * 0x10UL + ( 0x8 ) ) ) ) = M . vol ;
 ( * ( volatile UWORD * ) ( ( 0x00DFF400UL + ( ULONG ) ( M . canale ) * 0x10UL + ( 0xA ) ) ) ) = 5 ;
 ( * ( volatile UWORD * ) ( ( 0x00DFF400UL + ( ULONG ) ( M . canale ) * 0x10UL + ( 0xC ) ) ) ) = M . per ;
 M . ev_visti = * M . p_eventi ;
 ( * ( volatile UWORD * ) ( 0x00DFF29AUL ) ) = ( UWORD ) ( 0x8000U | M . bit ) ;
 ( * ( volatile UWORD * ) ( 0x00DFF296UL ) ) = ( UWORD ) ( 0x8000U | M . bit ) ;
 ( * ( volatile UWORD * ) ( 0x00DFF096UL ) ) = 0x8200 ;
 }

 static void hw_ferma ( void )
 {
 ( * ( volatile UWORD * ) ( 0x00DFF29AUL ) ) = M . bit ;
 ( * ( volatile UWORD * ) ( 0x00DFF296UL ) ) = M . bit ;
 ( * ( volatile UWORD * ) ( ( 0x00DFF400UL + ( ULONG ) ( M . canale ) * 0x10UL + ( 0x8 ) ) ) ) = 0 ;
 ( * ( volatile UWORD * ) ( 0x00DFF29CUL ) ) = M . bit ;
 }



 static void programma_dopo ( void )
 {
 if ( M . pr < M . wr ) {
 hw_blocco ( M . slot [ M . pr % M . nslot ] ) ;
 M . prossimo = ( LONG ) M . pr ;
 M . pr ++ ;
 } else {
 hw_blocco ( M . silenzio ) ;
 M . prossimo = - 1 ;
 }
 }


 static void evento ( void )
 {
 LONG fin = M . suona ;
 unsigned long long t = tempo_ora ( ) ;
 M . suona = M . prossimo ;
 if ( fin >= 0 ) M . rd = ( ULONG ) fin + 1 ;
 if ( M . suona >= 0 ) M . suonati ++ ;
 else { M . silenzi ++ ; if ( M . avviato ) M . buchi ++ ; }
 if ( M . ev_misurati == 0 ) M . t_primo = t ;
 M . t_ultimo = t ;
 M . ev_misurati ++ ;
 programma_dopo ( ) ;
 __Signal ( SysBase , ( M . task ) , ( M . sigmask ) ) ;
 }

 ULONG c_server ( APTR dati )
 {
 ULONG e , n ;
 ( void ) dati ;
 e = * M . p_eventi ;
 n = e - M . ev_visti ;
 if ( ! n ) return 0 ;
 M . ev_visti = e ;
 M . eventi += n ;
 if ( n > 4 ) n = 4 ;
 while ( n -- ) evento ( ) ;
 return 0 ;
 }

 static int metti_interrupt ( void )
 {
 volatile ULONG * vt ;
 ULONG off_old , off_ev , off_bit ;
 stub_size = ( ULONG ) ( ( UBYTE * ) stub_fine - ( UBYTE * ) stub_inizio ) ;
 off_old = ( ULONG ) ( ( UBYTE * ) & stub_old - ( UBYTE * ) stub_inizio ) ;
 off_ev = ( ULONG ) ( ( UBYTE * ) & stub_eventi - ( UBYTE * ) stub_inizio ) ;
 off_bit = ( ULONG ) ( ( UBYTE * ) & stub_bit - ( UBYTE * ) stub_inizio ) ;
 stub_mem = __AllocMem ( SysBase , ( stub_size ) , ( ( 1UL << 0 ) | ( 1UL << 16 ) ) ) ;
 if ( ! stub_mem ) return 0 ;
 __CopyMem ( SysBase , ( ( APTR ) stub_inizio ) , ( stub_mem ) , ( stub_size ) ) ;
 M . p_eventi = ( volatile ULONG * ) ( stub_mem + off_ev ) ;
 * M . p_eventi = 0 ;
 M . ev_visti = 0 ;
 __CacheClearU ( SysBase ) ;

 srv . is_Node . ln_Type = 2 ;
 srv . is_Node . ln_Pri = 10 ;
 srv . is_Node . ln_Name = ( char * ) "AmigaVSTRack A1" ;
 srv . is_Data = & M ;
 srv . is_Code = ( void ( * ) ( ) ) server_asm ;
 __AddIntServer ( SysBase , ( ( 3 ) ) , ( & srv ) ) ;
 server_messo = 1 ;

 vbr = __Supervisor ( SysBase , ( ( ULONG ( * ) ( ) ) leggivbr ) ) ;
 vt = ( volatile ULONG * ) vbr ;
 __Disable ( SysBase ) ;
 * ( volatile ULONG * ) ( stub_mem + off_old ) = vt [ 20 ] ;
 * ( volatile UWORD * ) ( stub_mem + off_bit ) = M . bit ;
 __CacheClearU ( SysBase ) ;
 vt [ 20 ] = ( ULONG ) stub_mem ;
 __Enable ( SysBase ) ;
 vettore_messo = 1 ;
 return 1 ;
 }

 static void togli_interrupt ( void )
 {
 volatile ULONG * vt = ( volatile ULONG * ) vbr ;
 ULONG off_bit = ( ULONG ) ( ( UBYTE * ) & stub_bit - ( UBYTE * ) stub_inizio ) ;
 ULONG off_old = ( ULONG ) ( ( UBYTE * ) & stub_old - ( UBYTE * ) stub_inizio ) ;
 if ( server_messo ) { __RemIntServer ( SysBase , ( ( 3 ) ) , ( & srv ) ) ; server_messo = 0 ; }
 if ( vettore_messo ) {
 int coperto ;
 __Disable ( SysBase ) ;
 * ( volatile UWORD * ) ( stub_mem + off_bit ) = 0 ;
 coperto = ( vt [ 20 ] != ( ULONG ) stub_mem ) ;
 if ( ! coperto ) vt [ 20 ] = * ( volatile ULONG * ) ( stub_mem + off_old ) ;
 __Enable ( SysBase ) ;
 vettore_messo = 0 ;
 if ( coperto ) {

 __PutStr ( DOSBase , ( "Nota: il vettore 20 e' stato preso da un altro programma dopo di noi: lascio in memoria il gestore (60 byte).\n" ) ) ;
 stub_mem = ( ( void * ) 0 ) ;
 }
 }
 if ( stub_mem ) { __FreeMem ( SysBase , ( stub_mem ) , ( stub_size ) ) ; stub_mem = ( ( void * ) 0 ) ; }
 }


 static UWORD be16 ( const UBYTE * p ) { return ( UWORD ) ( ( p [ 0 ] << 8 ) | p [ 1 ] ) ; }
 static void put16 ( UBYTE * p , UWORD v ) { p [ 0 ] = ( UBYTE ) ( v >> 8 ) ; p [ 1 ] = ( UBYTE ) v ; }
 static void put32 ( UBYTE * p , ULONG v ) { p [ 0 ] = ( UBYTE ) ( v >> 24 ) ; p [ 1 ] = ( UBYTE ) ( v >> 16 ) ; p [ 2 ] = ( UBYTE ) ( v >> 8 ) ; p [ 3 ] = ( UBYTE ) v ; }

 static void manda_fill ( LONG s , struct sockaddr_in * mac , UWORD ultimo_seq )
 {
 UBYTE p [ 16 ] ;
 ULONG coda = M . wr - M . rd ;
 p [ 0 ] = 'F' ; p [ 1 ] = 'I' ; p [ 2 ] = 'L' ; p [ 3 ] = 'L' ;
 put16 ( p + 4 , ultimo_seq ) ;
 put16 ( p + 6 , ( UWORD ) coda ) ;
 put32 ( p + 8 , M . buchi ) ;
 put32 ( p + 12 , M . suonati ) ;
 __sendto ( SocketBase , ( s ) , ( p ) , ( 16 ) , ( 0 ) , ( ( struct sockaddr * ) mac ) , ( sizeof ( * mac ) ) ) ;
 }


 int main ( void )
 {
 LONG arg [ 7 ] = { 0 , 0 , 0 , 0 , 0 , 0 , 0 } ;
 struct RDArgs * rd ;
 ULONG porta = 9000 , frame = 256 , coda = 8 , parti = 3 , vol = 0x40 , per = 74 ;
 int voluto = 0 ;
 LONG s = - 1 ;
 int sig = - 1 , i , rc = 20 ;
 UBYTE * pkt = ( ( void * ) 0 ) ;
 struct sockaddr_in me , mac , da ;
 int mac_noto = 0 ;
 UWORD ultimo_seq = 0 ; int seq_noto = 0 ;
 ULONG pacchetti = 0 , persi = 0 , vecchi = 0 , scartati = 0 , pieni = 0 ;
 unsigned long long t_stampa ;

 rd = __ReadArgs ( DOSBase , ( "PORTA/N,CANALE/N,FRAME/N,CODA/N,PARTI/N,VOL/N,PER/N" ) , ( arg ) , ( ( ( void * ) 0 ) ) ) ;
 if ( ! rd ) { __PrintFault ( DOSBase , ( __IoErr ( DOSBase ) ) , ( "RackA1" ) ) ; return 10 ; }
 if ( arg [ 0 ] ) porta = * ( LONG * ) arg [ 0 ] ;
 if ( arg [ 1 ] ) voluto = ( int ) * ( LONG * ) arg [ 1 ] ;
 if ( arg [ 2 ] ) frame = * ( LONG * ) arg [ 2 ] ;
 if ( arg [ 3 ] ) coda = * ( LONG * ) arg [ 3 ] ;
 if ( arg [ 4 ] ) parti = * ( LONG * ) arg [ 4 ] ;
 if ( arg [ 5 ] ) vol = * ( LONG * ) arg [ 5 ] ;
 if ( arg [ 6 ] ) per = * ( LONG * ) arg [ 6 ] ;
 __FreeArgs ( DOSBase , ( rd ) ) ;
 frame &= ~ 1UL ;
 if ( frame < 32 || frame > 2048 ) { __PutStr ( DOSBase , ( "FRAME deve essere fra 32 e 2048\n" ) ) ; return 10 ; }
 if ( coda < 2 || coda > 64 ) { __PutStr ( DOSBase , ( "CODA deve essere fra 2 e 64\n" ) ) ; return 10 ; }
 if ( parti < 1 || parti > coda ) parti = coda / 2 ;
 if ( vol > 0x80 ) vol = 0x80 ;
 if ( per < 60 || per > 200 ) per = 74 ;

 __asm_memset ( & M , 0 , sizeof ( M ) ) ;
 M . canale = - 1 ; M . suona = M . prossimo = - 1 ;
 M . frame = frame ; M . nslot = coda ; M . per = ( UWORD ) per ; M . vol = ( UWORD ) ( ( vol << 8 ) | vol ) ;
 M . task = __FindTask ( SysBase , ( ( ( void * ) 0 ) ) ) ;

 if ( ! tempo_apri ( ) ) { __PutStr ( DOSBase , ( "timer.device non si apre\n" ) ) ; return 20 ; }
 if ( ( sig = __AllocSignal ( SysBase , ( - 1 ) ) ) < 0 ) { __PutStr ( DOSBase , ( "niente segnali liberi\n" ) ) ; goto fine ; }
 M . sigmask = 1UL << sig ;
 for ( i = 0 ; i < ( int ) coda ; i ++ )
 if ( ! ( M . slot [ i ] = __AllocMem ( SysBase , ( frame * 4 ) , ( ( 1UL << 0 ) | ( 1UL << 16 ) ) ) ) ) { __PutStr ( DOSBase , ( "memoria insufficiente\n" ) ) ; goto fine ; }
 if ( ! ( M . silenzio = __AllocMem ( SysBase , ( frame * 4 ) , ( ( 1UL << 0 ) | ( 1UL << 16 ) ) ) ) ) { __PutStr ( DOSBase , ( "memoria insufficiente\n" ) ) ; goto fine ; }
 __CacheClearE ( SysBase , ( M . silenzio ) , ( frame * 4 ) , ( ( 1UL << 11 ) ) ) ;
 if ( ! ( pkt = __AllocMem ( SysBase , ( 8 + frame * 4 + 64 ) , ( ( 1UL << 0 ) ) ) ) ) { __PutStr ( DOSBase , ( "memoria insufficiente\n" ) ) ; goto fine ; }

 if ( ! ( SocketBase = __OpenLibrary ( SysBase , ( "bsdsocket.library" ) , ( 3 ) ) ) ) { __PutStr ( DOSBase , ( "bsdsocket.library non c'e': rete spenta?\n" ) ) ; goto fine ; }
 s = __socket ( SocketBase , ( 2 ) , ( 2 ) , ( 0 ) ) ;
 if ( s < 0 ) { __PutStr ( DOSBase , ( "socket() fallito\n" ) ) ; goto fine ; }
 __asm_memset ( & me , 0 , sizeof ( me ) ) ;
 me . sin_len = sizeof ( me ) ; me . sin_family = 2 ; me . sin_port = ( UWORD ) porta ; me . sin_addr . s_addr = 0x00000000UL ;
 if ( __bind ( SocketBase , ( s ) , ( ( struct sockaddr * ) & me ) , ( sizeof ( me ) ) ) < 0 ) { __Printf ( DOSBase , "bind sulla porta %ld fallito\n" , ( LONG ) porta ) ; goto fine ; }
 { LONG uno = 1 ; __IoctlSocket ( SocketBase , ( s ) , ( ( ( 0x80000000UL ) | ( ( sizeof ( __LONG ) & 0x1fff ) << 16 ) | ( ( ( 'f' ) ) << 8 ) | ( ( 126 ) ) ) ) , ( ( char * ) & uno ) ) ; }

 M . canale = prenota_canale ( voluto ) ;
 if ( M . canale < 0 ) { __PutStr ( DOSBase , ( "nessun canale Arne libero (o quello scelto e' occupato)\n" ) ) ; goto fine ; }
 M . bit = ( UWORD ) ( 1U << ( M . canale - 4 ) ) ;
 if ( ! metti_interrupt ( ) ) { __PutStr ( DOSBase , ( "memoria insufficiente per l'interrupt\n" ) ) ; goto fine ; }

 __Printf ( DOSBase , "RackA1: porta UDP %ld, canale Arne %ld, PER %ld = %ld Hz, blocchi da %ld frame (%ld us), coda %ld, parte dopo %ld\n" , ( LONG ) porta , ( LONG ) M . canale , ( LONG ) per , ( LONG ) ( 3546895UL / per ) , ( LONG ) frame , ( LONG ) ( ( unsigned long long ) frame * 1000000ULL * per / 3546895UL ) , ( LONG ) coda , ( LONG ) parti )

 ;
 __PutStr ( DOSBase , ( "Aspetto il Mac... (Ctrl+C per uscire)\n" ) ) ;
 rc = 0 ;
 t_stampa = tempo_ora ( ) ;

 for ( ; ; ) {
 fd_set rf ;
 struct timeval tv ;
 ULONG sigs = M . sigmask | ( 1 << 12 ) ;
 LONG n ;
 ( ( void ) __asm_memset ( ( & rf ) , 0 , sizeof ( * ( & rf ) ) ) ) ; ( ( void ) ( ( ( unsigned long ) s ) < 256 ? ( & rf ) -> fds_bits [ ( ( unsigned long ) s ) / ( sizeof ( fd_mask ) * 8 ) ] |= ( 1 << ( ( ( unsigned long ) s ) % ( sizeof ( fd_mask ) * 8 ) ) ) : 0 ) ) ;
 tv . tv_secs = 0 ; tv . tv_micro = 100000 ;
 n = __WaitSelect ( SocketBase , ( s + 1 ) , ( & rf ) , ( ( ( void * ) 0 ) ) , ( ( ( void * ) 0 ) ) , ( ( struct __timeval * ) & tv ) , ( & sigs ) ) ;
 if ( sigs & ( 1 << 12 ) ) break ;
 if ( n < 0 ) { __PutStr ( DOSBase , ( "WaitSelect: errore\n" ) ) ; break ; }


 for ( ; ; ) {
 LONG dl = sizeof ( da ) ;
 LONG len = __recvfrom ( SocketBase , ( s ) , ( pkt ) , ( 8 + frame * 4 + 64 ) , ( 0 ) , ( ( struct sockaddr * ) & da ) , ( & dl ) ) ;
 UWORD seq , nfr ;
 if ( len < 0 ) break ;
 if ( len < 8 || pkt [ 0 ] != 'A' || pkt [ 1 ] != 'R' || pkt [ 2 ] != 'N' || pkt [ 3 ] != 'E' ) { scartati ++ ; continue ; }
 seq = be16 ( pkt + 4 ) ; nfr = be16 ( pkt + 6 ) ;
 if ( nfr != frame || len != ( LONG ) ( 8 + nfr * 4 ) ) { scartati ++ ; continue ; }
 if ( ! mac_noto ) { mac = da ; mac_noto = 1 ; __Printf ( DOSBase , "Mac collegato: %ld.%ld.%ld.%ld\n" , ( LONG ) ( ( da . sin_addr . s_addr >> 24 ) & 255 ) , ( LONG ) ( ( da . sin_addr . s_addr >> 16 ) & 255 ) , ( LONG ) ( ( da . sin_addr . s_addr >> 8 ) & 255 ) , ( LONG ) ( da . sin_addr . s_addr & 255 ) )

 ; }
 pacchetti ++ ;
 if ( seq_noto ) {
 UWORD diff = ( UWORD ) ( seq - ( UWORD ) ( ultimo_seq + 1 ) ) ;
 if ( diff >= 0x8000U ) { vecchi ++ ; continue ; }
 persi += diff ;
 }
 ultimo_seq = seq ; seq_noto = 1 ;
 if ( M . wr - M . rd >= M . nslot ) { pieni ++ ; continue ; }
 {
 UBYTE * dst = M . slot [ M . wr % M . nslot ] ;
 __CopyMem ( SysBase , ( pkt + 8 ) , ( dst ) , ( frame * 4 ) ) ;
 __CacheClearE ( SysBase , ( dst ) , ( frame * 4 ) , ( ( 1UL << 11 ) ) ) ;
 M . wr ++ ;
 }
 }


 if ( ! M . avviato && M . wr - M . pr >= parti ) {
 __Disable ( SysBase ) ;
 hw_blocco ( M . slot [ M . pr % M . nslot ] ) ;
 M . suona = - 1 ; M . prossimo = ( LONG ) M . pr ; M . pr ++ ;
 M . avviato = 1 ;
 hw_avvia ( ) ;
 __Enable ( SysBase ) ;
 __PutStr ( DOSBase , ( "Suono partito.\n" ) ) ;
 }

 if ( mac_noto ) manda_fill ( s , & mac , ultimo_seq ) ;


 {
 unsigned long long ora = tempo_ora ( ) ;
 if ( ora - t_stampa >= ( unsigned long long ) tempo_hz ( ) * 5 ) {
 t_stampa = ora ;
 __Printf ( DOSBase , "pacchetti %ld  persi %ld  vecchi %ld  pieni %ld  | suonati %ld  buchi %ld  | coda %ld\n" , ( LONG ) pacchetti , ( LONG ) persi , ( LONG ) vecchi , ( LONG ) pieni , ( LONG ) M . suonati , ( LONG ) M . buchi , ( LONG ) ( M . wr - M . rd ) )

 ;
 }
 }
 }

 fine :
 if ( M . canale >= 0 && M . avviato ) { __Disable ( SysBase ) ; hw_ferma ( ) ; __Enable ( SysBase ) ; }
 togli_interrupt ( ) ;
 if ( M . canale >= 0 ) {
 unsigned long long dt = M . t_ultimo - M . t_primo ;
 libera_canale ( M . canale ) ;
 __Printf ( DOSBase , "\nFine. Pacchetti %ld, persi %ld, vecchi %ld, scartati %ld, coda piena %ld\n" , ( LONG ) pacchetti , ( LONG ) persi , ( LONG ) vecchi , ( LONG ) scartati , ( LONG ) pieni )
 ;
 __Printf ( DOSBase , "Blocchi suonati %ld, silenzi %ld, BUCHI (silenzi a suono partito) %ld, eventi %ld\n" , ( LONG ) M . suonati , ( LONG ) M . silenzi , ( LONG ) M . buchi , ( LONG ) M . eventi )
 ;
 if ( M . ev_misurati > 10 && dt > 0 ) {
 unsigned long long hz100 = ( unsigned long long ) ( M . ev_misurati - 1 ) * M . frame * tempo_hz ( ) * 100ULL / dt ;
 __Printf ( DOSBase , "Frequenza misurata con l'E-clock: %ld.%02ld Hz (E-clock %ld Hz, %ld blocchi)\n" , ( LONG ) ( hz100 / 100 ) , ( LONG ) ( hz100 % 100 ) , ( LONG ) tempo_hz ( ) , ( LONG ) ( M . ev_misurati - 1 ) )
 ;
 }
 }
 if ( s >= 0 ) __CloseSocket ( SocketBase , ( s ) ) ;
 if ( SocketBase ) __CloseLibrary ( SysBase , ( SocketBase ) ) ;
 if ( pkt ) __FreeMem ( SysBase , ( pkt ) , ( 8 + frame * 4 + 64 ) ) ;
 for ( i = 0 ; i < 64 ; i ++ ) if ( M . slot [ i ] ) __FreeMem ( SysBase , ( M . slot [ i ] ) , ( frame * 4 ) ) ;
 if ( M . silenzio ) __FreeMem ( SysBase , ( M . silenzio ) , ( frame * 4 ) ) ;
 if ( sig >= 0 ) __FreeSignal ( SysBase , ( sig ) ) ;
 tempo_chiudi ( ) ;
 ( void ) versione ;
 return rc ;
 }
 
