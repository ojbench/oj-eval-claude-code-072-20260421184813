#include <iostream>
#include <vector>
#include <string>
#include <map>
#include <sstream>
#include <iomanip>
#include <cstdint>
#include <cstring>

using namespace std;

uint8_t memory[1 << 20]; // 1MB memory
uint32_t regs[32];
uint32_t pc = 0;

uint32_t get_imm_i(uint32_t ins) {
    return (uint32_t)((int32_t)ins >> 20);
}

uint32_t get_imm_s(uint32_t ins) {
    int32_t imm = ((ins >> 7) & 0x1f) | (((ins >> 25) & 0x7f) << 5);
    if (imm & 0x800) imm |= 0xfffff000;
    return (uint32_t)imm;
}

uint32_t get_imm_b(uint32_t ins) {
    int32_t imm = ((ins >> 8) & 0xf) << 1;
    imm |= ((ins >> 25) & 0x3f) << 5;
    imm |= ((ins >> 7) & 0x1) << 11;
    imm |= ((ins >> 31) & 0x1) << 12;
    if (imm & 0x1000) imm |= 0xffffe000;
    return (uint32_t)imm;
}

uint32_t get_imm_u(uint32_t ins) {
    return ins & 0xfffff000;
}

uint32_t get_imm_j(uint32_t ins) {
    int32_t imm = ((ins >> 21) & 0x3ff) << 1;
    imm |= ((ins >> 20) & 0x1) << 11;
    imm |= ((ins >> 12) & 0xff) << 12;
    imm |= ((ins >> 31) & 0x1) << 20;
    if (imm & 0x100000) imm |= 0xffe00000;
    return (uint32_t)imm;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(NULL);

    string line;
    uint32_t addr = 0;
    while (cin >> line) {
        if (line[0] == '@') {
            addr = (uint32_t)stoul(line.substr(1), nullptr, 16);
        } else {
            uint32_t val = (uint32_t)stoul(line, nullptr, 16);
            memory[addr++] = (uint8_t)val;
        }
    }

    memset(regs, 0, sizeof(regs));

    while (true) {
        uint32_t ins;
        memcpy(&ins, &memory[pc], 4);

        if (ins == 0x0ff00513) { // end of program
            cout << dec << (regs[10] & 0xffu) << endl;
            break;
        }

        uint32_t opcode = ins & 0x7f;
        uint32_t rd = (ins >> 7) & 0x1f;
        uint32_t funct3 = (ins >> 12) & 0x7;
        uint32_t rs1 = (ins >> 15) & 0x1f;
        uint32_t rs2 = (ins >> 20) & 0x1f;
        uint32_t funct7 = (ins >> 25) & 0x7f;

        uint32_t next_pc = pc + 4;

        if (opcode == 0x37) { // lui
            regs[rd] = get_imm_u(ins);
        } else if (opcode == 0x17) { // auipc
            regs[rd] = pc + get_imm_u(ins);
        } else if (opcode == 0x6f) { // jal
            regs[rd] = pc + 4;
            next_pc = pc + get_imm_j(ins);
        } else if (opcode == 0x67) { // jalr
            uint32_t target = (regs[rs1] + get_imm_i(ins)) & ~1u;
            regs[rd] = pc + 4;
            next_pc = target;
        } else if (opcode == 0x63) { // branch
            bool cond = false;
            int32_t v1 = (int32_t)regs[rs1], v2 = (int32_t)regs[rs2];
            if (funct3 == 0x0) cond = (v1 == v2); // beq
            else if (funct3 == 0x1) cond = (v1 != v2); // bne
            else if (funct3 == 0x4) cond = (v1 < v2); // blt
            else if (funct3 == 0x5) cond = (v1 >= v2); // bge
            else if (funct3 == 0x6) cond = ((uint32_t)v1 < (uint32_t)v2); // bltu
            else if (funct3 == 0x7) cond = ((uint32_t)v1 >= (uint32_t)v2); // bgeu
            if (cond) next_pc = pc + get_imm_b(ins);
        } else if (opcode == 0x03) { // load
            uint32_t maddr = regs[rs1] + get_imm_i(ins);
            if (funct3 == 0x0) { // lb
                int8_t val = (int8_t)memory[maddr];
                regs[rd] = (uint32_t)(int32_t)val;
            } else if (funct3 == 0x1) { // lh
                int16_t val;
                memcpy(&val, &memory[maddr], 2);
                regs[rd] = (uint32_t)(int32_t)val;
            } else if (funct3 == 0x2) { // lw
                int32_t val;
                memcpy(&val, &memory[maddr], 4);
                regs[rd] = (uint32_t)val;
            } else if (funct3 == 0x4) { // lbu
                uint8_t val = memory[maddr];
                regs[rd] = (uint32_t)val;
            } else if (funct3 == 0x5) { // lhu
                uint16_t val;
                memcpy(&val, &memory[maddr], 2);
                regs[rd] = (uint32_t)val;
            }
        } else if (opcode == 0x23) { // store
            uint32_t maddr = regs[rs1] + get_imm_s(ins);
            if (funct3 == 0x0) { // sb
                memory[maddr] = (uint8_t)regs[rs2];
            } else if (funct3 == 0x1) { // sh
                uint16_t val = (uint16_t)regs[rs2];
                memcpy(&memory[maddr], &val, 2);
            } else if (funct3 == 0x2) { // sw
                uint32_t val = regs[rs2];
                memcpy(&memory[maddr], &val, 4);
            }
        } else if (opcode == 0x13) { // imm
            int32_t imm = (int32_t)get_imm_i(ins);
            if (funct3 == 0x0) regs[rd] = regs[rs1] + (uint32_t)imm; // addi
            else if (funct3 == 0x2) regs[rd] = ((int32_t)regs[rs1] < imm) ? 1 : 0; // slti
            else if (funct3 == 0x3) regs[rd] = (regs[rs1] < (uint32_t)imm) ? 1 : 0; // sltiu
            else if (funct3 == 0x4) regs[rd] = regs[rs1] ^ (uint32_t)imm; // xori
            else if (funct3 == 0x6) regs[rd] = regs[rs1] | (uint32_t)imm; // ori
            else if (funct3 == 0x7) regs[rd] = regs[rs1] & (uint32_t)imm; // andi
            else if (funct3 == 0x1) regs[rd] = regs[rs1] << (imm & 0x1f); // slli
            else if (funct3 == 0x5) {
                if (!(funct7 & 0x20)) regs[rd] = regs[rs1] >> (imm & 0x1f); // srli
                else regs[rd] = (uint32_t)((int32_t)regs[rs1] >> (imm & 0x1f)); // srai
            }
        } else if (opcode == 0x33) { // reg-reg
            if (funct3 == 0x0) {
                if (!(funct7 & 0x20)) regs[rd] = regs[rs1] + regs[rs2]; // add
                else regs[rd] = regs[rs1] - regs[rs2]; // sub
            } else if (funct3 == 0x1) regs[rd] = regs[rs1] << (regs[rs2] & 0x1f); // sll
            else if (funct3 == 0x2) regs[rd] = ((int32_t)regs[rs1] < (int32_t)regs[rs2]) ? 1 : 0; // slt
            else if (funct3 == 0x3) regs[rd] = (regs[rs1] < regs[rs2]) ? 1 : 0; // sltu
            else if (funct3 == 0x4) regs[rd] = regs[rs1] ^ regs[rs2]; // xor
            else if (funct3 == 0x5) {
                if (!(funct7 & 0x20)) regs[rd] = regs[rs1] >> (regs[rs2] & 0x1f); // srl
                else regs[rd] = (uint32_t)((int32_t)regs[rs1] >> (regs[rs2] & 0x1f)); // sra
            } else if (funct3 == 0x6) regs[rd] = regs[rs1] | regs[rs2]; // or
            else if (funct3 == 0x7) regs[rd] = regs[rs1] & regs[rs2]; // and
        }

        regs[0] = 0;
        pc = next_pc;
    }

    return 0;
}
