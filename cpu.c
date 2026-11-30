#include "cpu_common.h"

/* 每个阶段通过 CPU 结构体中的暂存值传递数据。请补全以下六个阶段。 */
void fetch(CPU *cpu)
{
    //从模拟内存读取数据: 以 cpu->pc 为地址, 读取 1 Byte, 存入 byte0
    uint64_t byte0 = read_mem(cpu, cpu->pc, 1);
    //检查读取内存是否成功, 如果 cpu->stat 不为 AOK, 则直接返回
    if (cpu->stat != AOK) return;

    //将 byte0 的高 4 位存入 cpu->icode, 低 4 位存入 cpu->ifun
    cpu->icode = (int)(byte0 >> 4);
    cpu->ifun = (int)(byte0 & 15);
    int icode = cpu->icode;
    int has_reg = 0;
    int has_valC = 0;

    //根据指令类型设置 has_reg 和 has_valC 标志, 表示是否需要读取寄存器和立即数
    switch (icode) {
        case I_HALT:
        case I_NOP:
        case I_RET:
            break;

        case I_RRMOVQ:
        case I_ALU:
        case I_PUSHQ:
        case I_POPQ:
            has_reg = 1;
            break;

        case I_IRMOVQ:
        case I_RMMOVQ:
        case I_MRMOVQ:
            has_reg = 1;
            has_valC = 1;
            break;

        case I_JMP:
        case I_CALL:
            has_valC = 1;
            break;

        default:
            cpu->stat = INS;
            return;
    }

    //检查 ifun 的取值, max_ifun 表示该指令类型允许的最大 ifun 值, 如果 ifun 超过该值, 则设置 cpu->stat 为 INS 并返回
    int max_ifun = 0;
    if (icode == I_RRMOVQ || icode == I_JMP) {
        max_ifun = 6;
    } else if (icode == I_ALU) {
        max_ifun = 3;
    }
    if (cpu->ifun > max_ifun) {
        cpu->stat = INS;
        return;
    }

    //next 表示下一条指令的地址, 初始值为 pc + 1, 因为当前指令至少占用 1 Byte
    uint64_t next = cpu->pc + 1;
    cpu->rA = RNONE;
    cpu->rB = RNONE;
    cpu->valC = 0;

    //如果需要读取寄存器, 则从内存中读取 1 Byte, 解析出 rA 和 rB 的值, 并检查是否需要 RNONE
    if (has_reg) {
        uint64_t reg_byte = read_mem(cpu, next, 1);
        if (cpu->stat != AOK) return;

        //将 reg_byte 的高 4 位存入 cpu->rA, 低 4 位存入 cpu->rB, 并将 next 加 1
        cpu->rA = (int)(reg_byte >> 4);
        cpu->rB = (int)(reg_byte & 15);
        next ++;

        //检查寄存器编号是否符合指令要求, 对于 I_IRMOVQ, rA 必须为 RNONE; 对于 I_PUSHQ 和 I_POPQ, rB 必须为 RNONE
        int need_none_a = (icode == I_IRMOVQ);
        int need_none_b = (icode == I_PUSHQ || icode == I_POPQ);
        if ((cpu->rA == RNONE) != need_none_a || (cpu->rB == RNONE) != need_none_b) {
            cpu->stat = INS;
            return;
        }
    }
    
    //如果需要读取立即数, 则从内存中读取 8 Byte, 存入 cpu->valC, 并将 next 加 8
    if (has_valC) {
        cpu->valC = read_mem(cpu, next, 8);
        if (cpu->stat != AOK) return;
        next += 8;
    }

    //将 cpu->valP 设置为 next, 表示下一条指令的地址
    cpu->valP = next;
    if (icode == I_HALT) {
        cpu->stat = HLT;
    }
}

void decode(CPU *cpu)
{
    //给两个源寄存器 srcA 和 srcB 赋初值为 RNONE, 表示没有指定寄存器
    int srcA = RNONE;
    int srcB = RNONE;

    //根据指令类型选择源寄存器, 并将其编号存入 srcA 和 srcB
    switch (cpu->icode) {
        case I_RRMOVQ:
            srcA = cpu->rA;
            break;

        case I_RMMOVQ:
        case I_ALU:
            srcA = cpu->rA;
            srcB = cpu->rB;
            break;

        case I_MRMOVQ:
            srcB = cpu->rB;
            break;

        case I_PUSHQ:
            srcA = cpu->rA;
            srcB = RSP;
            break;

        case I_POPQ:
        case I_RET:
            srcA = RSP;
            srcB = RSP;
            break;

        case I_CALL:
            srcB = RSP;
            break;

        default:
            break;
    }

    //根据源寄存器编号从寄存器文件中读取值, 如果寄存器编号为 RNONE, 则将对应的值设置为 0
    cpu->valA = (srcA != RNONE) ? cpu->reg[srcA] : 0;
    cpu->valB = (srcB != RNONE) ? cpu->reg[srcB] : 0;
}

void execute(CPU *cpu)
{
    //取出操作数, 初始化结果
    uint64_t a = cpu->valA;
    uint64_t b = cpu->valB;
    cpu->valE = 0;
    cpu->cnd = 0;

    //根据指令类别选择执行逻辑
    switch (cpu->icode) {
        case I_RRMOVQ:
            cpu->valE = a;
            cpu->cnd = check_cond(cpu, cpu->ifun);
            break;

        case I_IRMOVQ:
            cpu->valE = cpu->valC;
            break;

        case I_RMMOVQ:
        case I_MRMOVQ:
            cpu->valE = b + cpu->valC;
            break;

        case I_PUSHQ:
        case I_CALL:
            cpu->valE = b - 8;
            break;

        case I_POPQ:
        case I_RET:
            cpu->valE = b + 8;
            break;

        case I_JMP:
            cpu->cnd = check_cond(cpu, cpu->ifun);
            break;

        case I_ALU:{
            uint64_t result;
            switch (cpu->ifun) {
                case 0: // addq
                    result = b + a;
                    break;
                case 1: // subq
                    result = b - a;
                    break;
                case 2: // andq
                    result = b & a;
                    break;
                case 3: // xorq
                    result = b ^ a;
                    break;
                default:
                    return;
            }

            //取出 a, b 和计算结果 result 的符号位
            int sign_a = (int)(a >> 63);
            int sign_b = (int)(b >> 63);
            int sign_result = (int)(result >> 63);

            cpu->valE = result;
            //结果为 0 时, ZF 设为1
            cpu->zf = (result == 0);
            //将结果的符号位存入 SF
            cpu->sf = sign_result;
            //加法 ifun=0, a, b 同号, 但结果和 b 异号; 减法 ifun=1, a, b 异号, 结果与 b 异号; 以上情况说明发生溢出
            cpu->of = (cpu->ifun == 0 && sign_a == sign_b && sign_result != sign_b) ||
                      (cpu->ifun == 1 && sign_a != sign_b && sign_result != sign_b);
            break;
        }

        default:
            break;
    }
}

void memory_stage(CPU *cpu)
{
    cpu->valM = 0;

    //根据指令类别选择要进行的操作是读还是写
    switch (cpu->icode) {
        case I_RMMOVQ:
        case I_PUSHQ:
            write_mem(cpu, cpu->valE, 8, cpu->valA);
            break;

        case I_CALL:
            write_mem(cpu, cpu->valE, 8, cpu->valP);
            break;

        case I_MRMOVQ:
            cpu->valM = read_mem(cpu, cpu->valE, 8);
            break;

        case I_POPQ:
        case I_RET:
            cpu->valM = read_mem(cpu, cpu->valA, 8);
            break;

        default:
            break;
    }
}

void write_back(CPU *cpu)
{
    //执行结果 dstE 设为默认值
    int dstE = RNONE;
    //访存结果 dstM 设为默认值
    int dstM = RNONE;

    //根据指令类别, 决定设置哪个目标寄存器编号
    switch (cpu->icode) {
        case I_RRMOVQ:
            if (cpu->cnd) {
                dstE = cpu->rB;
            }
            break;

        case I_IRMOVQ:
        case I_ALU:
            dstE = cpu->rB;
            break;

        case I_MRMOVQ:
            dstM = cpu->rA;
            break;

        case I_PUSHQ:
        case I_CALL:
        case I_RET:
            dstE = RSP;
            break;

        case I_POPQ:
            dstE = RSP;
            dstM = cpu->rA;
            break;

        default:
            break;
    }

    //将结果写入寄存器
    if (dstE != RNONE) {
        cpu->reg[dstE] = cpu->valE;
    }
    if (dstM != RNONE) {
        cpu->reg[dstM] = cpu->valM;
    }
}

void update_pc(CPU *cpu)
{
    //根据指令类型决定下一条指令的地址
    switch (cpu->icode) {
        case I_CALL:
            cpu->pc = cpu->valC;
            break;

        case I_JMP:
            cpu->pc = cpu->cnd ? cpu->valC : cpu->valP;
            break;

        case I_RET:
            cpu->pc = cpu->valM;
            break;

        default:
            cpu->pc = cpu->valP;
            break;
    }
}
