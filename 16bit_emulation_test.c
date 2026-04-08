#include <stdio.h>
#include <assert.h>

#include "lab1.h"

/* these functions are already provided in emulate.c
 */
extern void store2(struct cpu *cpu, uint16_t data, uint16_t addr);
extern uint16_t load2(struct cpu *cpu, uint16_t addr);

/* set all registers, flags, and memory to zero
 */
void zerocpu(struct cpu *cpu)
{
    cpu->Z = cpu->N = 0;
    cpu->PC = cpu->SP = 0;
    for (int i = 0; i < 8; i++)
        cpu->R[i] = 0;
    memset(cpu->memory, 0, 64*1024);
}

/* 0000 : 5073      : ADD R3 + R6 -> R1
 */
void test1(struct cpu *cpu)
{
    zerocpu(cpu);
    cpu->R[3] = 5;
    cpu->R[6] = 10;
    store2(cpu, 0x5073, 0);

    int val = emulate(cpu);
    assert(val == 0);
    assert(cpu->R[1] == 15);
}

/* 0002 : 3402 0008 : STORE.B R2 -> *0x0008
 */
void test2(struct cpu *cpu)
{
    zerocpu(cpu);
    cpu->R[2] = 0x1234;
    store2(cpu, 0x3402, 2);
    store2(cpu, 0x0008, 4);
    cpu->PC = 2;

    int val = emulate(cpu);
    assert(val == 0);
    assert(cpu->R[2] == 0x1234);
    assert(cpu->memory[0x0007] == 0); /* not here */
    assert(cpu->memory[0x0008] == 0x34); /* store single byte here */
    assert(cpu->memory[0x0009] == 0); /* not here */
}

// SET test
void test3(struct cpu *cpu) {
    zerocpu(cpu);

    //SET R1 = 0x1234
    store2(cpu, 0x1001, cpu->PC);
    store2(cpu, 0x1234, cpu->PC + 2);

    int val1 = emulate(cpu);

    assert(cpu->R[1] == 0x1234);
    assert(cpu->R[2] == 0);
    assert(cpu->PC == 4);

    // SET R3 = 0x12AB:
    store2(cpu, 0x1003, cpu->PC);
    store2(cpu, 0x12AB, cpu->PC + 2);

    int val2 = emulate(cpu);

    assert(cpu->R[3] == 0x12AB);
    assert(cpu->R[4] == 0);
    assert(cpu->PC == 8);

}

// LOAD test
// word mode
void test4(struct cpu *cpu) {
    zerocpu(cpu);

    //LOAD R1 <- *0x5678
    store2(cpu, 0xABCD, 0x5678);
    store2(cpu, 0x2001, cpu->PC);
    store2(cpu, 0x5678, cpu->PC + 2);

    int val1 = emulate(cpu);

    assert(cpu->R[1] == 0xABCD);
    assert(cpu->R[2] == 0);
    assert(cpu->PC == 4);

    // LOAD R2 <- *R1:
    cpu->R[1] = 0x5678;
    store2(cpu, 0x280A, cpu->PC);

    int val2 = emulate(cpu);

    assert(cpu->R[2] == 0xABCD);
    assert(cpu->PC == 6);

}

//byte mode
void test5(struct cpu *cpu) {
    zerocpu(cpu);

    //LOAD.B R1 <- *0x1234
    store2(cpu, 0xABCD, 0x1234);
    store2(cpu, 0x2401, cpu->PC);
    store2(cpu, 0x1234, cpu->PC + 2);

    int val1 = emulate(cpu);

    assert(cpu->R[1] == 0xCD);
    assert(cpu->R[2] == 0);
    assert(cpu->PC == 4);

    // LOAD.B R2 <- *R1:
    cpu->R[1] = 0x1234;
    store2(cpu, 0x2C0A, cpu->PC);

    int val2 = emulate(cpu);

    assert(cpu->R[2] == 0xCD);
    assert(cpu->PC == 6);

}

//STORE test
//word mode
void test6(struct cpu *cpu) {
    zerocpu(cpu);

    //STORE R1 -> 0x5678
    cpu->R[1] = 0xABCD;
    store2(cpu, 0x3001, cpu->PC);
    store2(cpu, 0x5678, cpu->PC + 2);

    int val1 = emulate(cpu);

    assert(cpu->memory[0x5678 + 1] == 0xAB);
    assert(cpu->memory[0x5678] == 0xCD);
    assert(cpu->PC == 4);

    //STORE R4->R3
    cpu->R[4] = 0xABCD;
    cpu->R[3] = 0x5678;
    store2(cpu, 0x381C, cpu->PC);

    int val2 = emulate(cpu);

    assert(cpu->memory[0x5678] == 0xCD);
    assert(cpu->memory[0x5678 + 1] == 0xAB);
    assert(cpu->PC == 6);

}

//byte mode
void test7(struct cpu *cpu) {
    zerocpu(cpu);

    //STORE.B R1 -> 0x5678
    cpu->R[1] = 0xABCD;
    store2(cpu, 0x3401, cpu->PC);
    store2(cpu, 0x5678, cpu->PC + 2);

    int val1 = emulate(cpu);

    assert(cpu->memory[0x5678] == 0xCD);
    assert(cpu->memory[0x5678 + 1] == 0);
    assert(cpu->PC == 4);

    //STORE.B R4->R3
    cpu->R[4] = 0xABCD;
    cpu->R[3] = 0x5678;
    store2(cpu, 0x3C1C, cpu->PC);

    int val2 = emulate(cpu);

    assert(cpu->memory[0x5678] == 0xCD);
    assert(cpu->memory[0x5678 + 1] == 0);
    assert(cpu->PC == 6);

}

//COPY test
void test8(struct cpu *cpu) {
    zerocpu(cpu);

    //COPY R1 -> R7
    cpu->R[1] = 0x2234;
    store2(cpu, 0x4071, cpu->PC);

    int val1 = emulate(cpu);

    assert(cpu->R[7] == 0x2234);
    assert(cpu->PC == 2);

    //COPY R1 -> SP
    store2(cpu, 0x4081, cpu->PC);

    int val2 = emulate(cpu);

    assert(cpu->SP == 0x2234);
    assert(cpu->PC == 4);

    //COPY SP -> R2
    store2(cpu, 0x4028, cpu->PC);

    int val3 = emulate(cpu);

    assert(cpu->R[2] == 0x2234);
    assert(cpu->PC == 6);
}

//Arithmetic test
//addiion
void test9(struct cpu *cpu) {
    zerocpu(cpu);

    //ADD R1 + R2 -> R[3]
    cpu->R[1] = 0x0001;
    cpu->R[2] = 0x0003;
    store2(cpu, 0x50D1, cpu->PC);
    int val1 = emulate(cpu);

    assert(cpu->R[3] == 0x0004);
    assert(cpu->PC = 2);

    //ADDI R1 + 2 -> R[3]
    store2(cpu, 0x52D1, cpu->PC);
    int val2 = emulate(cpu);

    assert(cpu->R[3] == 0x0003);
    assert(cpu->PC = 4);
}

//subtraction
void test10(struct cpu *cpu) {
    zerocpu(cpu);

    //SUB R1 - R2 -> R[3]
    cpu->R[1] = 0x0006;
    cpu->R[2] = 0x0003;
    store2(cpu, 0x54D1, cpu->PC);

    int val1 = emulate(cpu);

    assert(cpu->R[3] == 0x0003);
    assert(cpu->PC = 2);

    //SUBI R1 - 2 -> R[3]
    store2(cpu, 0x56D1, cpu->PC);

    int val2 = emulate(cpu);

    assert(cpu->R[3] == 0x0004);
    assert(cpu->PC = 4);
}

//logic
void test11(struct cpu *cpu) {
    zerocpu(cpu);

    //AND R1 & R2 -> R3
    cpu->R[1] = 0x1234;
    cpu->R[2] = 0x5678;
    store2(cpu, 0x58D1, cpu->PC);

    int val1 = emulate(cpu);

    assert(cpu->R[3] == 0x1230);
    assert(cpu->PC = 2);

    //OR R1 | R2 -> R3
    store2(cpu, 0x5AD1, cpu->PC);

    int val2 = emulate(cpu);

    assert(cpu->R[3] == 0x567C);
    assert(cpu->PC = 4);

    //SHIFTR R1 >> R2 -> R3
    cpu->R[2] = 0x0003;
    store2(cpu, 0x5CD1, cpu->PC);

    int val3 = emulate(cpu);

    assert(cpu->R[3] == 0x0246);
    assert(cpu->PC = 4);

    //XOR R1 ^ R2 -> R3
    cpu->R[1] = 0x1234;
    cpu->R[2] = 0x5678;
    store2(cpu, 0x5ED1, cpu->PC);

    int val4 = emulate(cpu);

    assert(cpu->R[3] == 0x444C);
    assert(cpu->PC = 2);

}

//JMP
void test12(struct cpu *cpu) {
    zerocpu(cpu);
    //JMP R3
    cpu->R[3] = 0x1234;
    store2(cpu, 0x7003, cpu->PC);

    int val = emulate(cpu);
    assert(cpu->PC == cpu->R[3]);

    //JMP 0x5432
    store2(cpu, 0x6003, cpu->PC);
    store2(cpu, 0x5432, cpu->PC + 2);

    int val1 = emulate(cpu);
    assert(cpu->PC == 0x5432);

    //N = 0, Z = 1
    cpu->N = 0;
    cpu->Z = 1;
    store2(cpu, 0x7203, cpu->PC); //JMP_Z
    emulate(cpu);
    assert(cpu->PC == cpu->R[3]);

    store2(cpu, 0x7404, cpu->PC); //JMP_NZ
    emulate(cpu);
    assert(cpu->PC == cpu->R[3] + 2);

    store2(cpu, 0x7605, cpu->PC); //JMP_LT
    emulate(cpu);
    assert(cpu->PC == cpu->R[3] + 4);

    store2(cpu, 0x7806, cpu->PC); //JMP_GT
    emulate(cpu);
    assert(cpu->PC == cpu->R[3] + 6);

    store2(cpu, 0x7A07, cpu->PC); //JMP_LE
    emulate(cpu);
    assert(cpu->PC == cpu->R[7]);

    store2(cpu, 0x7C01, cpu->PC); //JMP_GE
    emulate(cpu);
    assert(cpu->PC == cpu->R[1]);

}

//CALL test
void test13(struct cpu *cpu) {
    
    // CALL 0x1234
    zerocpu(cpu);
    store2(cpu, 0x8000, cpu->PC);
    store2(cpu, 0x1234, cpu->PC + 2);
    
    uint16_t dest = cpu->PC + 4;

    emulate(cpu);

    assert(cpu->PC == 0x1234);
    assert(load2(cpu, cpu->SP) == dest);

    //CALL R3

    zerocpu(cpu);
    store2(cpu, 0x9003, cpu->PC);
    
    
    uint16_t dest2 = cpu->PC + 2;

    emulate(cpu);

    assert(cpu->PC == cpu->R[3]);
    assert(load2(cpu, cpu->SP) == dest2);

}

//RET
void test14(struct cpu *cpu) {

    //cont'd on the cpu status from last test : PC -> R[3], SP -> 2
    store2(cpu, 0xA000, cpu->PC);
    emulate(cpu);
    assert(cpu->PC = 2);
    assert(cpu->SP = 4);

}

//PUSH
void test15(struct cpu *cpu){
    zerocpu(cpu);
    //PUSH R1;
    cpu->R[1] = 0x1415;
    store2(cpu, 0xB001, cpu->PC);

    emulate(cpu);
    
    assert(load2(cpu, cpu->SP) == 0x1415);
}

//POP
void test16(struct cpu *cpu){
    //cont'd on the cpu status from last test
    //POP R3
    store2(cpu, 0xC003, cpu->PC);
    emulate(cpu);
    assert(cpu->R[3] == 0x1415);
    assert(cpu->SP == 0);
}

//HALT
void test17(struct cpu *cpu){
    
    store2(cpu, 0xF003, cpu->PC);
    int val = emulate(cpu);
    assert(val == 1);
}


char memory[64*1024];
struct cpu cpu;

int main(int argc, char **argv)
{
    test1(&cpu);
    test2(&cpu);
    test3(&cpu);
    test4(&cpu);
    test5(&cpu);
    test6(&cpu);
    test7(&cpu);
    test8(&cpu);
    test9(&cpu);
    test10(&cpu);
    test11(&cpu);
    test12(&cpu);
    test13(&cpu);
    test14(&cpu);
    test15(&cpu);
    test16(&cpu);
    test17(&cpu);
    printf("all tests PASS\n");
}
