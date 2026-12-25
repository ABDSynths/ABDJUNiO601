import { defineConfig } from 'vitest/config';
import path from 'node:path';

const root = path.resolve(__dirname);
const sharedRoot = path.resolve(root, '..', 'ABDShared');
const bankManagerWorkspaceRoot = path.resolve(root, '..', 'ABDBankManager', 'packages', 'workspace', 'src');

export default defineConfig({
  test: {
    include: ['Tests/**/*.test.js'],
    environment: 'node',
  },
  resolve: {
    alias: {
      '@abdsynths/bank-manager-workspace': path.join(bankManagerWorkspaceRoot, 'index.js'),
      '@abdsynths/shared/utils/BanksStorage/index.js': path.join(sharedRoot, 'Utils', 'BanksStorage', 'index.js'),
      '@abdsynths/shared/components/BankManager/index.js': path.join(sharedRoot, 'Components', 'BankManager', 'index.js'),
    },
  },
});
