#ifndef CPU_COMMON_H
#define CPU_COMMON_H

#include <stdint.h>
#include <stdio.h>

#define MEM_SIZE 8192

enum { AOK = 1, HLT, ADR, INS };
enum { RAX, RCX, RDX, RBX, RSP, RBP, RSI, RDI,
       R8, R9, R10, R11, R12, R13, R14, RNONE };
enum { I_HALT, I_NOP, I_RRMOVQ, I_IRMOVQ, I_RMMOVQ, I_MRMOVQ,
       I_ALU, I_JMP, I_CALL, I_RET, I_PUSHQ, I_POPQ };

//定义了结构体CPU, 内有模拟内存, 寄存器, 程序计数器, 以及各阶段传递的数据
typedef struct {
    //模拟内存: 每个元素存 1 Byte, 保存机器码, 程序数据, 栈上的返回地址等
    uint8_t memory[MEM_SIZE];
    //模拟寄存器: 每个元素保存 64 位, 编号 0~14 对应实际寄存器, 15 是 RNONE, 表示没有指定寄存器
    uint64_t reg[16];
    //程序计数器: 保存下一次取指要访问的地址
    uint64_t pc;
    //在 fetch 阶段产生: valC 是指令自带的 8 Byte 常量; valP=pc+指令长度, 即按顺序执行的下一条地址
    uint64_t valC, valP;
    //在 decode 阶段产生: 代表从选定的源寄存器读出的内容
    uint64_t valA, valB;
    //在 execute 阶段产生, 是执行阶段算出的值: 可以是算数结果, 访存地址, 新栈指针等
    uint64_t valE;
    //在 memory_stage 阶段产生: 是从数据内存读出的 8 Byte 值
    uint64_t valM;
    //机器运行状态: AOK=1 表示正常, HLT=2 表示执行 halt, ADR=3 表示地址错误, INS=4 表示非法指令
    int stat;
    //条件码: ZF 表示运算结果是否为零, SF 是结果的最高位(符号位), OF 表示是否发生有符号溢出
    int zf, sf, of;
    //在 fetch 阶段产生, 是首字节的高低 4 位: icode 表示指令类别, ifun 区分类别内的操作
    int icode, ifun;
    //在 fetch 阶段产生, 是两个寄存器编号: 具体含义由具体指令决定
    int rA, rB;
    //在 execute 阶段产生, 判断当前条件是否成立: 决定是否条件跳转, 决定是否在条件传送中写目标寄存器
    int cnd;
} CPU;

uint64_t read_mem(CPU *cpu, uint64_t addr, unsigned size);
void write_mem(CPU *cpu, uint64_t addr, unsigned size, uint64_t value);
int check_cond(const CPU *cpu, int ifun);
void fetch(CPU *cpu);
void decode(CPU *cpu);
void execute(CPU *cpu);
void memory_stage(CPU *cpu);
void write_back(CPU *cpu);
void update_pc(CPU *cpu);

#endif
