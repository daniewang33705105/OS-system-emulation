/*
 * file:        emulate-soln.c
 * description: solution to Lab 1
 */

#include <stdio.h>
#include <stdlib.h>

#include "lab1.h"

void store2(struct cpu *cpu, uint16_t data, uint16_t addr) {
    cpu->memory[addr] = data & 0xFF;
    cpu->memory[addr+1] = (data >> 8) & 0xFF;
}

uint16_t load2(struct cpu *cpu, uint16_t addr) {
    return (cpu->memory[addr] | (cpu->memory[addr+1] << 8));
}


/* emulate(struct cpu*) - emulate a single instruction
 *     - returns 1 for halt, 0 for no halt 
 */
bool emulate(struct cpu *cpu)
{
    uint16_t insn = load2(cpu, cpu->PC);
    uint16_t opcode = (insn & 0xF000) >> 12;

    switch(opcode) {
        
        //SET
        case 0x1: {

            int a = insn & 0x7;
            int value = load2(cpu, cpu->PC + 2);

            cpu->R[a] = value;
            cpu->PC = cpu->PC + 4;
            return false;
            
        }

        //LOAD
        case 0x2: {

            int a = insn & 7;
            int b = (insn >> 3) & 7;
            int byte = ((insn >> 10) & 1) != 0;
            int direct = ((insn >> 11) & 1) == 0;

            if (direct){
                int16_t addr = load2(cpu, cpu->PC+2);
                if (byte){
                    cpu->R[a] = cpu->memory[addr];
                    cpu->PC = cpu->PC + 4;
                }else {
                    cpu->R[a] = load2(cpu, addr);
                    cpu->PC = cpu->PC + 4;
                }
            } else {
                if (byte){
                    cpu->R[a] = cpu->memory[cpu->R[b]];
                    cpu->PC = cpu->PC + 2;
                }else {
                    cpu->R[a] = load2(cpu, cpu->R[b]);
                    cpu->PC = cpu->PC + 2;
                }
            }
            return false;

        }

        //STORE
        case 0x3: {
            int a = insn & 7;
            int b = (insn >> 3) & 7;
            int byte = ((insn >> 10) & 1) != 0;
            int direct = ((insn >> 11) & 1) == 0;

            if (direct) {
                uint16_t addr = load2(cpu, cpu->PC + 2);
                if (byte) {
                    cpu->memory[addr] = cpu->R[a] & 0xFF;
                } else {
                    store2(cpu, cpu->R[a], addr);
                }
                cpu->PC += 4;
            } else {
                if (byte) {
                    cpu->memory[cpu->R[b]] = cpu->R[a] & 0xFF;
                } else {
                    store2(cpu, cpu->R[a], cpu->R[b]);
                }
                cpu->PC += 2;
            }
            return false;
        }

        //COPY
        case 0x4: {
            int s = insn & 0x000F;  
            int d = (insn >> 4) & 0x000F;

            uint16_t ori_val;

            if (s == 8) {
                ori_val = cpu->SP;
            } else {
                ori_val = cpu->R[s];
            }

            if (d == 8) {
                cpu->SP = ori_val;
            } else {
                cpu->R[d] = ori_val;
            }

            cpu->PC += 2;
            return false;
        }

        //Arithmetic
        case 0x5: {
            int a = insn & 7;
            int b = (insn >> 3) & 7;
            int c = (insn >> 6) & 7;
            int o = (insn >> 9) & 7;

            switch (o) {
                case 0x0: // ADD
                    cpu->R[c] = cpu->R[a] + cpu->R[b];
                    break;

                case 0x1: { // ADDI
                    cpu->R[c] = cpu->R[a] + b;
                    break;
                }

                case 0x2: // SUB
                    cpu->R[c] = cpu->R[a] - cpu->R[b];
                    break;

                case 0x3: { // SUBI
                    cpu->R[c] = cpu->R[a] - b;
                    break;
                }

                case 0x4: // AND
                    cpu->R[c] = cpu->R[a] & cpu->R[b];
                    break;

                case 0x5: // OR
                    cpu->R[c] = cpu->R[a] | cpu->R[b];
                    break;

                case 0x6: // SHIFTR
                    cpu->R[c] = cpu->R[a] >> cpu->R[b];
                    break;

                case 0x7: // XOR
                    cpu->R[c] = cpu->R[a] ^ cpu->R[b];
                    break;
            }

            cpu->Z = (cpu->R[c] == 0);
            cpu->N = (cpu->R[c] & 0x8000) != 0;

            cpu->PC += 2;
            return false;
        }

        //JMP_ABS
        case 0x6: {
            
            int c = (insn >> 9) & 7;

            switch(c) {
                //unconditional
                case 0x0: {
                    cpu->PC = load2(cpu, cpu->PC + 2);
                    break;
                }

                //JMP_Z
                case 0x1: {
                    if (cpu->Z) {
                        cpu->PC = load2(cpu, cpu->PC + 2);
                    }else {
                        cpu->PC = cpu->PC + 4;
                    }
                    break;
                }

                //JMP_NZ
                case 0x2: {
                    if (!cpu->Z) {
                        cpu->PC = load2(cpu, cpu->PC + 2);
                    }else {
                        cpu->PC = cpu->PC + 4;
                    }
                    break;
                }

                //JMP_LT
                case 0x3: {
                    if (cpu->N) {
                        cpu->PC = load2(cpu, cpu->PC + 2);
                    }else {
                        cpu->PC = cpu->PC + 4;
                    }
                    break;
                }

                //JMP_GT
                case 0x4: {
                    if (!cpu->N && !cpu->Z) {
                        cpu->PC = load2(cpu, cpu->PC + 2);
                    }else {
                        cpu->PC = cpu->PC + 4;
                    }
                    break;
                }

                //JMP_LE
                case 0x5: {
                    if (cpu->N || cpu->Z) {
                        cpu->PC = load2(cpu, cpu->PC + 2);
                    }else {
                        cpu->PC = cpu->PC + 4;
                    }
                    break;
                }

                //JMP_GE
                case 0x6: {
                    if (!cpu->N) {
                        cpu->PC = load2(cpu, cpu->PC + 2);
                    }else {
                        cpu->PC = cpu->PC + 4;
                    }
                    break;
                }

                default:
                    cpu->PC = cpu->PC + 4;
                    break;

            }
            return false;

        }

        //JMP_IND
        case 0x7: {

            int c = (insn >> 9) & 7;
            int a = insn & 7;

            switch(c) {
                //unconditional
                case 0x0: {
                    cpu->PC = cpu->R[a];
                    break;
                }

                //JMP_Z
                case 0x1: {
                    if (cpu->Z) {
                        cpu->PC = cpu->R[a];
                    }else {
                        cpu->PC = cpu->PC + 2;
                    }
                    break;
                }

                //JMP_NZ
                case 0x2: {
                    if (!cpu->Z) {
                        cpu->PC = cpu->R[a];
                    }else {
                        cpu->PC = cpu->PC + 2;
                    }
                    break;
                }

                //JMP_LT
                case 0x3: {
                    if (cpu->N) {
                        cpu->PC = cpu->R[a];
                    }else {
                        cpu->PC = cpu->PC + 2;
                    }
                    break;
                }

                //JMP_GT
                case 0x4: {
                    if (!cpu->N && !cpu->Z) {
                        cpu->PC = cpu->R[a];
                    }else {
                        cpu->PC = cpu->PC + 2;
                    }
                    break;
                }

                //JMP_LE
                case 0x5: {
                    if (cpu->N || cpu->Z) {
                        cpu->PC = cpu->R[a];
                    }else {
                        cpu->PC = cpu->PC + 2;
                    }
                    break;
                }

                //JMP_GE
                case 0x6: {
                    if (!cpu->N) {
                        cpu->PC = cpu->R[a];
                    }else {
                        cpu->PC = cpu->PC + 2;
                    }
                    break;
                }

                default:
                    cpu->PC = cpu->PC + 2;
                    break;
                    
            }
            return false;
        }

        //CALL_ABS
        case 0x8: {
            cpu->SP = cpu->SP - 2;
            store2(cpu, cpu->PC + 4, cpu->SP);

            uint16_t dest_addr = load2(cpu, cpu->PC + 2);
            cpu->PC = dest_addr;

            return false;
        }

        //CALL_IND
        case 0x9: {
            int a = insn & 7;
            cpu->SP = cpu->SP - 2;
            store2(cpu, cpu->PC + 2, cpu->SP);

            cpu->PC = cpu->R[a];

            return false;
        }

        //RET
        case 0xA:{
            uint16_t dest_addr = load2(cpu, cpu->SP);
            cpu->PC = dest_addr;
            cpu->SP = cpu->SP + 2;
            return false;
        }

        //PUSH
        case 0xB: {
            int a = insn & 7;
            cpu->SP = cpu->SP - 2;
            store2(cpu, cpu->R[a], cpu->SP);
            cpu->PC = cpu->PC + 2;
            return false;
        }

        //POP
        case 0xC: {
            int a = insn & 7;
            uint16_t dest_addr = load2(cpu, cpu->SP);
            cpu->R[a] = dest_addr;
            cpu->SP = cpu->SP + 2;
            cpu->PC = cpu->PC + 2;
            return false;
        }

        //IN
        case 0xD: {
            int a = insn & 7;
            cpu->R[a] = fgetc(stdin);
            cpu->PC = cpu->PC + 2;
            return false;
        }

        //OUT
        case 0xE: {
            int a = insn & 7;
            fputc(cpu->R[a], stdout);
            cpu->PC = cpu->PC + 2;
            return false;
        }

        //HAULT
        case 0xF: {
            return true;
        }

    }
    return false;
}