import { Navigate, Route, Routes } from 'react-router-dom'

import AppLayout from '@/components/layout/AppLayout'
import AuthLayout from '@/components/layout/AuthLayout'
import ProtectedRoute from '@/components/shared/ProtectedRoute'
import DashboardPage from '@/pages/dashboard/DashboardPage'
import DevicePage from '@/pages/device/DevicePage'
import NotFoundPage from '@/pages/NotFoundPage'
import SignInPage from '@/pages/auth/SignInPage'
import SignUpPage from '@/pages/auth/SignUpPage'
import AccountSettingsPage from '@/pages/settings/account/AccountSettingsPage'
import DeviceManagePage from '@/pages/settings/devices/DeviceManagePage'
import DeviceSettingsPage from '@/pages/settings/devices/DeviceSettingsPage'
import SettingsLayout from '@/pages/settings/SettingsLayout'
import ZoneSettingsPage from '@/pages/settings/zones/ZoneSettingsPage'

import type { ReactElement } from 'react'

/** Peta rute aplikasi: publik, privat, dan pengaturan bertingkat. */
const App = (): ReactElement => (
  <Routes>
    <Route element={<AuthLayout />}>
      <Route path="/masuk" element={<SignInPage />} />
      <Route path="/daftar" element={<SignUpPage />} />
    </Route>

    <Route element={<ProtectedRoute />}>
      <Route element={<AppLayout />}>
        <Route index element={<DashboardPage />} />
        <Route path="perangkat/:deviceId" element={<DevicePage />} />

        <Route path="pengaturan" element={<SettingsLayout />}>
          <Route index element={<Navigate to="zona" replace />} />
          <Route path="zona" element={<ZoneSettingsPage />} />
          <Route path="perangkat" element={<DeviceSettingsPage />} />
          <Route path="perangkat/:deviceId" element={<DeviceManagePage />} />
          <Route path="akun" element={<AccountSettingsPage />} />
        </Route>
      </Route>
    </Route>

    <Route path="*" element={<NotFoundPage />} />
  </Routes>
)

export default App
