#include <iostream>

// TIP To <b>Run</b> code, press <shortcut actionId="Run"/> or
// click the <icon src="AllIcons.Actions.Execute"/> icon in the gutter.
int main() {


    return 0;
}


virtual void enterUnit(SimpleIRParser::UnitContext * ctx) override {
    // filename
    cout << "\t.file \"" << filename << "\"" << endl;
    cout << "\t.section .note.GNU-stack,\"\",@progbits" << endl;
    cout << "\t.text" << endl;
}

virtual void enterLocalVariables(SimpleIRParser::LocalVariablesContext * ctx) override {
    auto variables = ctx->variables;
    // start from of an offset of 2x bytewidth from rbp, 1 to start after rbp
    // and another 1 to skip rbx which will have already been pushed
    int starting_offset = 2;
    for (int variable_i = 0; variable_i < variables.size(); variable_i++) {
        string variable = variables[variable_i]->getText();
        int offset = (starting_offset + variable_i) * bytewidth;
        symtab[variable] = -1 * offset;
    }
    // compute size of the stack space needed
    int stackspace = variables.size() * bytewidth;
    // ceiling to 8 bytes
    stackoffset = std::ceil(stackspace / 8) * 8;
    // align to 16 bytes, accounting for rbx being pushed by adding 8
    stackoffset += (stackoffset + 8) % 16;
    // emit the subtraction to allocate stack space
    cout << "\t# allocate stack space for locals" << endl;
    cout << "\tsub\t$" << stackoffset << ", %rsp" << endl;
}

virtual void enterAssign(SimpleIRParser::AssignContext * ctx) override {
    string operand = operand_to_string(ctx->operand);
    cout << "\t# assign " << ctx->operand->getText() << " to " << ctx->variable->getText() << endl;
    cout << "\tmov\t" << operand << ", %rax" << endl;
    cout << "\tmov\t%rax, " << symtab[ctx->variable->getText()] << "(%rbp)" << endl;
}


// TIP See CLion help at <a
// href="https://www.jetbrains.com/help/clion/">jetbrains.com/help/clion/</a>.
//  Also, you can try interactive lessons for CLion by selecting
//  'Help | Learn IDE Features' from the main menu.